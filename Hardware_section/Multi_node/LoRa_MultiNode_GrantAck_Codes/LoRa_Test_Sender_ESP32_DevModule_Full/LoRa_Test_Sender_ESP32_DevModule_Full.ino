/*
  LoRa test sender - ESP32 Dev Module + DPS310 + BME680 + TLV493D + RYLR896
  Wiring: ESP32 GPIO16 RX2 <- RYLR896 TX; GPIO17 TX2 -> RYLR896 RX; common GND.
  Set NODE_ID to a unique address for every sender. The receiver uses address 2.
  All radios must use the same NETWORKID, BAND, and PARAMETER.

  AT response handling:
  - Waits up to 10 seconds for the RYLR896 response to AT+SEND.
  - Accepts CR/LF line endings and a bare +OK.
  - Preserves incoming +RCV= lines received while waiting for +OK.
  - Counts attempts, module-accepted commands, and send errors separately.

  Note: +OK means the module accepted the send command; it does not confirm
  that the receiver received the packet.
  DATA packets are transmitted only after a receiver GRANT message.
*/
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <Adafruit_DPS310.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME680.h>
#include <Tlv493d.h>

HardwareSerial lora(2);
Adafruit_DPS310 dps;
Adafruit_BME680 bme;
Tlv493d magSensor;

static const int RX_PIN = 16;
static const int TX_PIN = 17;
// Give every sender a different address. Example: 1, 3, and 4.
static const int NODE_ID = 3;
static const int MY_ADDRESS = NODE_ID;
static const int PEER_ADDRESS = 2;

static const uint32_t LORA_BAUD = 115200;
static const uint32_t TEST_MS = 60000;  // Advertised pacing window; NOT a hard stop.
static const uint32_t AT_TIMEOUT_MS = 10000;  // Increased from 2500 ms
static const uint32_t RADIO_SETUP_DELAY_MS = 300;

String rxLine;
String deferredLines[8];
uint8_t deferredLineCount = 0;
bool active = false;
bool stopping = false;
bool sendBusy = false;
bool dataAckPending = false;
uint16_t pendingAckSeq = 0;

uint32_t sessionId = 0;
uint32_t startedAt = 0;
uint32_t nextSendAt = 0;
uint32_t intervalMs = 600;
uint32_t slotCycleMs = 0;
uint32_t lastTxStartMs = 0;
uint32_t lastTxEndMs = 0;
uint32_t txDurationSumMs = 0;
uint32_t txDurationMinMs = UINT32_MAX;
uint32_t txDurationMaxMs = 0;

uint16_t targetPackets = 100;
uint16_t txAttempts = 0;
uint16_t txAccepted = 0;
uint16_t txErrors = 0;
uint16_t sequenceNo = 1;

String makeData(uint16_t seq);
void sendGrantedData(uint16_t seq);

void queueDeferredLine(const String &line) {
  if (!line.startsWith("+RCV=")) return;
  if (deferredLineCount < 8) {
    deferredLines[deferredLineCount++] = line;
  } else {
    Serial.println("{\"type\":\"sender_warning\",\"message\":\"DEFERRED_RCV_QUEUE_FULL\"}");
  }
}

void queryRadio(const char *command) {
  lora.println(command);
  String line;
  uint32_t started = millis();
  while ((uint32_t)(millis() - started) < 500) {
    while (lora.available()) {
      char c = (char)lora.read();
      if (c == '\r' || c == '\n') {
        line.trim();
        if (line.length()) {
          Serial.printf("{\"type\":\"radio_query\",\"command\":\"%s\",\"response\":\"%s\"}\n", command, line.c_str());
          line = "";
        }
      } else if (line.length() < 256) {
        line += c;
      }
    }
    delay(1);
  }
}

String payloadFromRcv(const String &line) {
  int p = line.indexOf("+RCV=");
  if (p < 0) return "";

  String body = line.substring(p + 5);
  int c1 = body.indexOf(',');
  if (c1 < 0) return "";

  int c2 = body.indexOf(',', c1 + 1);
  int last = body.lastIndexOf(',');
  int prev = body.lastIndexOf(',', last - 1);

  if (c2 < 0 || prev <= c2 || last <= prev) return "";
  return body.substring(c2 + 1, prev);
}

void handleLine(const String &line);

void emitSendError(const char *message, const String &detail) {
  String safe = detail;
  safe.replace("\\", "\\\\");
  safe.replace("\"", "\\\"");
  safe.replace("\r", "\\r");
  safe.replace("\n", "\\n");
  Serial.printf(
    "{\"type\":\"sender_error\",\"message\":\"%s\",\"last_response\":\"%s\"}\n",
    message, safe.c_str()
  );
}

bool sendPayload(const String &payload, uint32_t timeout = AT_TIMEOUT_MS) {
  if (sendBusy) {
    Serial.println("{\"type\":\"sender_error\",\"message\":\"SEND_REENTRANCY_BLOCKED\"}");
    return false;
  }

  String cmd = "AT+SEND=" + String(PEER_ADDRESS) + "," +
               String(payload.length()) + "," + payload;

  sendBusy = true;

  // Remove only stale bytes already in the UART receive buffer before the
  // transaction starts. Incoming data after this point is handled below.
  while (lora.available()) {
    char c = (char)lora.read();
    if (c == '\n' && rxLine.length()) {
      rxLine.trim();
      queueDeferredLine(rxLine);
      rxLine = "";
    } else if (c != '\r' && c != '\n' && rxLine.length() < 512) {
      rxLine += c;
    }
  }

  Serial.printf(
    "{\"type\":\"sender_tx_command\",\"payload_length\":%u,\"timeout_ms\":%lu}\n",
    (unsigned int)payload.length(), (unsigned long)timeout
  );

  lora.println(cmd);

  const uint32_t t0 = millis();
  String line;
  String lastLine;
  bool ok = false;
  bool moduleError = false;

  while ((uint32_t)(millis() - t0) < timeout) {
    while (lora.available()) {
      char c = (char)lora.read();

      if (c == '\r' || c == '\n') {
        line.trim();

        if (line.length()) {
          lastLine = line;

          if (line == "+OK") {
            ok = true;
            line = "";
            break;
          }

          if (line.startsWith("+ERR")) {
            moduleError = true;
            break;
          }

          if (line.startsWith("+RCV=")) {
            // Preserve every inbound control packet, including DATA_ACK and
            // the following GRANT, until the current AT+SEND transaction ends.
            queueDeferredLine(line);
          } else {
            Serial.printf(
              "{\"type\":\"sender_at_info\",\"line\":\"%s\"}\n",
              line.c_str()
            );
          }

          line = "";
        }
      } else {
        if (line.length() < 512) {
          line += c;
        } else {
          lastLine = "RESPONSE_LINE_TOO_LONG";
          line = "";
        }

        // Recognize +OK immediately, even before CR/LF arrives.
        if (line == "+OK") {
          ok = true;
          lastLine = line;
          break;
        }

        if (line.startsWith("+ERR")) {
          lastLine = line;
          moduleError = true;
          break;
        }
      }
    }

    if (ok || moduleError) break;
    delay(1);
  }

  sendBusy = false;

  if (moduleError) {
    emitSendError("AT_SEND_MODULE_ERROR", lastLine);
    return false;
  }

  if (!ok) {
    String diagnostic = lastLine.length() ? lastLine : line;
    if (diagnostic.isEmpty()) diagnostic = "NO_RESPONSE_BYTES";
    emitSendError("AT_SEND_TIMEOUT", diagnostic);
    return false;
  }

  return true;
}

void handlePayload(const String &p) {
  if (p.startsWith("PING|")) {
    sendPayload("PONG|" + p.substring(5) + "|" + String(NODE_ID));
    return;
  }

  if (p.startsWith("START|")) {
    int a = p.indexOf('|', 6);
    int b = (a >= 0) ? p.indexOf('|', a + 1) : -1;
    int c = (b >= 0) ? p.indexOf('|', b + 1) : -1;
    int d = (c >= 0) ? p.indexOf('|', c + 1) : -1;
    int e = (d >= 0) ? p.indexOf('|', d + 1) : -1;
    if (a < 0 || b < 0) return;

    uint32_t sid = (uint32_t)p.substring(6, a).toInt();
    int count = p.substring(a + 1, b).toInt();
    uint32_t duration = (uint32_t)p.substring(b + 1, c >= 0 ? c : p.length()).toInt();
    uint32_t startDelay = c >= 0 ? (uint32_t)p.substring(c + 1, d >= 0 ? d : p.length()).toInt() : 0;
    uint32_t slotOffset = d >= 0 ? (uint32_t)p.substring(d + 1, e >= 0 ? e : p.length()).toInt() : 0;
    slotCycleMs = e >= 0 ? (uint32_t)p.substring(e + 1).toInt() : 0;

    if (count < 1 || count > 500 || duration < 1000) return;

    sessionId = sid;
    targetPackets = (uint16_t)count;
    txAttempts = 0;
    txAccepted = 0;
    txErrors = 0;
    sequenceNo = 1;
    lastTxStartMs = 0;
    lastTxEndMs = 0;
    txDurationSumMs = 0;
    txDurationMinMs = UINT32_MAX;
    txDurationMaxMs = 0;
    stopping = false;

    intervalMs = max((uint32_t)1, duration / (uint32_t)count);
    if (!slotCycleMs) slotCycleMs = intervalMs;
    startedAt = millis() + startDelay;
    nextSendAt = UINT32_MAX;
    dataAckPending = false;
    pendingAckSeq = 0;

    if (sendPayload("START_ACK|" + String(sessionId) + "|" + String(NODE_ID))) {
      active = true;
      Serial.printf(
        "{\"type\":\"sender_test_started\",\"session\":%lu,\"target_packets\":%u,"
        "\"duration_ms\":%lu,\"target_interval_ms\":%lu,\"start_delay_ms\":%lu,\"slot_offset_ms\":%lu,\"slot_cycle_ms\":%lu}\n",
        (unsigned long)sessionId,
        targetPackets,
        (unsigned long)duration,
        (unsigned long)intervalMs,
        (unsigned long)startDelay,
        (unsigned long)slotOffset,
        (unsigned long)slotCycleMs
      );
    } else {
      active = false;
      Serial.println("{\"type\":\"sender_error\",\"message\":\"START_ACK_SEND_FAILED\"}");
    }
    return;
  }

  if (p.startsWith("GRANT|") && active) {
    int a = p.indexOf('|', 7);
    int b = (a >= 0) ? p.indexOf('|', a + 1) : -1;
    if (a < 0) return;
    uint32_t sid = (uint32_t)p.substring(6, a).toInt();
    uint16_t seq = (uint16_t)p.substring(a + 1, b >= 0 ? b : p.length()).toInt();
    int grantNode = b >= 0 ? p.substring(b + 1).toInt() : NODE_ID;
    if (sid != sessionId || grantNode != NODE_ID || seq < 1 || seq > targetPackets) return;
    sendPayload("GRANT_ACK|" + String(sessionId) + "|" + String(NODE_ID) + "|" + String(seq));
    Serial.printf("{\"type\":\"sender_grant_ack\",\"session\":%lu,\"seq\":%u}\n",
                  (unsigned long)sessionId, seq);
    sendGrantedData(seq);
    return;
  }

  if (p.startsWith("DATA_ACK|") && active) {
    int a = p.indexOf('|', 9);
    int b = (a >= 0) ? p.indexOf('|', a + 1) : -1;
    uint32_t sid = a >= 0 ? (uint32_t)p.substring(9, a).toInt() : 0;
    uint16_t seq = (a >= 0) ? (uint16_t)p.substring(a + 1, b >= 0 ? b : p.length()).toInt() : 0;
    if (sid == sessionId && seq == pendingAckSeq) {
      dataAckPending = false;
      Serial.printf("{\"type\":\"sender_data_ack\",\"session\":%lu,\"seq\":%u}\n",
                    (unsigned long)sessionId, seq);
    }
    return;
  }

  if (p.startsWith("STOP|") && active &&
      (uint32_t)p.substring(5).toInt() == sessionId) {
    stopping = true;
  }
}

void handleLine(const String &line) {
  if (line.startsWith("+RCV=")) {
    Serial.printf("{\"type\":\"sender_radio_rx\",\"line\":\"%s\"}\n", line.c_str());
  }
  String p = payloadFromRcv(line);
  if (p.length()) handlePayload(p);
}

void readLoRa() {
  while (deferredLineCount) {
    String s = deferredLines[0];
    for (uint8_t i = 1; i < deferredLineCount; i++) deferredLines[i - 1] = deferredLines[i];
    deferredLineCount--;
    handleLine(s);
  }

  while (lora.available()) {
    char c = (char)lora.read();

    if (c == '\r') continue;

    if (c == '\n') {
      rxLine.trim();
      if (rxLine.length()) handleLine(rxLine);
      rxLine = "";
    } else if (rxLine.length() < 512) {
      rxLine += c;
    } else {
      rxLine = "";
    }
  }
}

String makeData(uint16_t seq) {
  sensors_event_t te, pe;
  float temp = NAN;
  float pressure = NAN;

  if (dps.temperatureAvailable() && dps.pressureAvailable()) {
    dps.getEvents(&te, &pe);
    temp = te.temperature;
    pressure = pe.pressure;  // Intentionally unchanged per request.
  }

  bool bok = bme.performReading();
  float hum = bok ? bme.humidity : NAN;
  float gas = bok ? bme.gas_resistance : NAN;

  magSensor.updateData();

  String p = "DATA|" + String(sessionId) + "|" + String(NODE_ID) + "|" + String(seq);
  p += "|T=" + String(temp, 2);
  p += "|P=" + String(pressure, 2);
  p += "|H=" + String(hum, 2);
  p += "|G=" + String(gas, 0);
  p += "|MX=" + String(magSensor.getX(), 2);
  p += "|MY=" + String(magSensor.getY(), 2);
  p += "|MZ=" + String(magSensor.getZ(), 2);

  return p;
}

void sendGrantedData(uint16_t seq) {
  if (!active || sendBusy) {
    Serial.println("{\"type\":\"sender_error\",\"message\":\"GRANT_REJECTED_BUSY\"}");
    return;
  }

  String packet = makeData(seq);
  const uint32_t txStart = millis();
  const uint32_t sincePreviousStart = txAttempts ? (uint32_t)(txStart - lastTxStartMs) : 0;
  txAttempts++;
  bool ok = sendPayload(packet);
  const uint32_t txEnd = millis();
  const uint32_t transactionMs = (uint32_t)(txEnd - txStart);
  txDurationSumMs += transactionMs;
  if (transactionMs < txDurationMinMs) txDurationMinMs = transactionMs;
  if (transactionMs > txDurationMaxMs) txDurationMaxMs = transactionMs;
  if (ok) {
    txAccepted++;
    dataAckPending = true;
    pendingAckSeq = seq;
  } else {
    txErrors++;
    dataAckPending = false;
  }

  Serial.printf(
    "{\"type\":\"token_tx_timing\",\"session\":%lu,\"seq\":%u,\"attempt\":%u,\"module_accepted\":%s,\"tx_start_ms\":%lu,\"tx_end_ms\":%lu,\"send_transaction_ms\":%lu,\"since_previous_tx_start_ms\":%lu}\n",
    (unsigned long)sessionId, seq, txAttempts, ok ? "true" : "false",
    (unsigned long)txStart, (unsigned long)txEnd, (unsigned long)transactionMs,
    (unsigned long)sincePreviousStart);
  lastTxStartMs = txStart;
  lastTxEndMs = txEnd;
}

void finishTest(const char *reason) {
  if (!active) return;

  active = false;

  String done = "DONE|" + String(sessionId) + "|" +
                String(txAttempts) + "|" + String(txAccepted) + "|" +
                String(txErrors) + "|" + reason;

  // Best-effort completion markers; don't block the summary indefinitely.
  sendPayload(done);
  delay(150);
  sendPayload(done);

  Serial.printf(
    "{\"type\":\"sender_test_done\",\"session\":%lu,\"tx_attempts\":%u,"
    "\"tx_accepted\":%u,\"send_errors\":%u,\"mean_send_transaction_ms\":%.2f,"
    "\"min_send_transaction_ms\":%lu,\"max_send_transaction_ms\":%lu,\"reason\":\"%s\"}\n",
    (unsigned long)sessionId, txAttempts, txAccepted, txErrors,
    txAttempts ? (double)txDurationSumMs / txAttempts : 0.0,
    txAttempts && txDurationMinMs != UINT32_MAX ? (unsigned long)txDurationMinMs : 0UL,
    (unsigned long)txDurationMaxMs, reason
  );
}

void setup() {
  Serial.begin(115200);
  delay(1200);

  Wire.begin(21, 22);
  Wire.setClock(100000);

  lora.begin(LORA_BAUD, SERIAL_8N1, RX_PIN, TX_PIN);
  delay(800);

  // Configure address and network ID. Keep existing radio BAND/PARAMETER
  // configuration unchanged; both radios must already match.
  lora.println("AT+ADDRESS=" + String(MY_ADDRESS));
  delay(RADIO_SETUP_DELAY_MS);
  while (lora.available()) lora.read();

  lora.println("AT+NETWORKID=10");
  delay(RADIO_SETUP_DELAY_MS);
  while (lora.available()) lora.read();

  queryRadio("AT+ADDRESS?");
  queryRadio("AT+NETWORKID?");
  queryRadio("AT+BAND?");
  queryRadio("AT+PARAMETER?");

  bool dpsOk = dps.begin_I2C();
  bool bmeOk = bme.begin(0x76);
  magSensor.begin();

  Serial.printf(
    "{\"type\":\"sender_ready\",\"address\":%d,\"network_id\":10,"
    "\"dps310_ok\":%s,\"bme680_ok\":%s,\"serial_baud\":115200}\n",
    MY_ADDRESS, dpsOk ? "true" : "false", bmeOk ? "true" : "false"
  );
}

void loop() {
  readLoRa();

  if (!active) {
    delay(2);
    return;
  }

  uint32_t now = millis();

  if (stopping) {
    finishTest("receiver_stop");
    return;
  }

  // In token mode, DATA is sent only from the GRANT handler above.
  (void)now;
}
