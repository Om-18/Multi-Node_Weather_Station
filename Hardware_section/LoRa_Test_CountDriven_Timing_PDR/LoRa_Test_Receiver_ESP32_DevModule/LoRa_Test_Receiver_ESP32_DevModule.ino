/*
  Multi-node LoRa test receiver - ESP32 Dev Module + RYLR896

  Configure SENDER_IDS to match the unique AT+ADDRESS value used by each
  sender. The receiver itself uses address 2. All radios must share the same
  NETWORKID, BAND, and PARAMETER.

  Serial Monitor: 115200 baud. Enter distance_m,packet_count
  (example: 2,100). Type end to stop an active run and print summaries.

  The receiver handshakes with every configured sender, sends one common
  future start time with a per-node slot offset, then keeps separate
  statistics for each node.
*/
#include <Arduino.h>
#include <math.h>

HardwareSerial lora(2);
static const int RX_PIN = 16;
static const int TX_PIN = 17;
static const int MY_ADDRESS = 2;
static const int DISCOVERY_ADDRESS = 0;  // RYLR896 broadcast address
static const uint32_t LORA_BAUD = 115200;
static const uint32_t ADVERTISED_PACING_MS = 60000;
static const uint32_t HANDSHAKE_MS = 8000;
static const uint32_t RUN_SAFETY_TIMEOUT_MS = 45UL * 60UL * 1000UL;
static const uint32_t START_DELAY_MS = 5000;
static const uint32_t SLOT_SPACING_MS = 300;
static const uint32_t NODE_CONTROL_GAP_MS = 120;
static const uint8_t MAX_RUNS = 20;

static const uint8_t SENDER_IDS[] = {1, 3, 4};
static const uint8_t NODE_COUNT = sizeof(SENDER_IDS) / sizeof(SENDER_IDS[0]);
static_assert(NODE_COUNT <= 8, "Keep NODE_COUNT at or below 8");

struct NodeStats {
  uint8_t address;
  bool pong, startSent, startAck, done;
  bool seen[1001];
  uint16_t rxTotal, rxUnique, duplicates, malformed;
  uint16_t txAttempts, txAccepted, txErrors;
  bool txKnown;
  long rssiSum;
  int rssiMin, rssiMax;
  float snrSum;
  int snrMin, snrMax;
  uint32_t lastRxMs, rxIntervalSumMs, rxIntervalMinMs, rxIntervalMaxMs;
  uint16_t rxIntervalCount;
};

struct NodeSummary {
  uint8_t address;
  bool participated, completed, txKnown;
  uint16_t target, rxTotal, rxUnique, duplicates, malformed;
  uint16_t txAttempts, txAccepted, txErrors;
  long rssiSum;
  int rssiMin, rssiMax;
  float snrSum;
  int snrMin, snrMax;
  uint32_t rxIntervalSumMs, rxIntervalMinMs, rxIntervalMaxMs;
  uint16_t rxIntervalCount;
};

struct RunRecord {
  uint32_t sid;
  float distance;
  uint16_t target;
  bool completed;
  uint32_t startMs, endMs;
  NodeSummary node[NODE_COUNT];
};

RunRecord runs[MAX_RUNS];
NodeStats currentNodes[NODE_COUNT];
uint8_t runCount = 0;
int current = -1;
uint32_t nextSid = 1;
String radioLine, usbLine;
String deferredRadioLines[8];
uint8_t deferredRadioCount = 0;

enum State { WAIT_DISTANCE, WAIT_PONG, WAIT_ACK, ACTIVE };
State state = WAIT_DISTANCE;
bool stopPending = false;
uint32_t stateStarted = 0, stopAt = 0;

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

String rcvPayload(const String &line) {
  int p = line.indexOf("+RCV=");
  if (p < 0) return "";
  String b = line.substring(p + 5);
  int c1 = b.indexOf(','), c2 = b.indexOf(',', c1 + 1);
  int last = b.lastIndexOf(','), prev = b.lastIndexOf(',', last - 1);
  if (c1 < 0 || c2 < 0 || prev <= c2 || last <= prev) return "";
  return b.substring(c2 + 1, prev);
}

int rcvSource(const String &line) {
  int p = line.indexOf("+RCV=");
  if (p < 0) return -1;
  String b = line.substring(p + 5);
  int c = b.indexOf(',');
  return c < 0 ? -1 : b.substring(0, c).toInt();
}

int rcvRssi(const String &line) {
  int p = line.indexOf("+RCV=");
  if (p < 0) return 0;
  String b = line.substring(p + 5);
  int last = b.lastIndexOf(','), prev = b.lastIndexOf(',', last - 1);
  if (last < 0 || prev < 0) return 0;
  return b.substring(prev + 1, last).toInt();
}

int rcvSnr(const String &line) {
  int p = line.indexOf("+RCV=");
  if (p < 0) return 0;
  String b = line.substring(p + 5);
  int last = b.lastIndexOf(',');
  return last < 0 ? 0 : b.substring(last + 1).toInt();
}

int nodeIndex(int address) {
  for (uint8_t i = 0; i < NODE_COUNT; i++) {
    if (currentNodes[i].address == address) return i;
  }
  return -1;
}

String part(const String &s, int idx) {
  int start = 0;
  for (int i = 0; i < idx; i++) {
    int bar = s.indexOf('|', start);
    if (bar < 0) return "";
    start = bar + 1;
  }
  int end = s.indexOf('|', start);
  if (end < 0) end = s.length();
  return s.substring(start, end);
}

float field(const String &p, const char *key) {
  String wanted = String(key) + "=";
  int pos = p.indexOf(wanted);
  if (pos < 0) return NAN;
  pos += wanted.length();
  int end = p.indexOf('|', pos);
  if (end < 0) end = p.length();
  String v = p.substring(pos, end);
  v.trim();
  if (!v.length() || v == "nan" || v == "inf") return NAN;
  return v.toFloat();
}

void event(const char *name, const char *msg) {
  Serial.printf("{\"type\":\"event\",\"event\":\"%s\",\"message\":\"%s\"}\n", name, msg);
}

void queueRadioLine(const String &line) {
  if (!line.startsWith("+RCV=")) return;
  if (deferredRadioCount < 8) {
    deferredRadioLines[deferredRadioCount++] = line;
  } else {
    Serial.println("{\"type\":\"receiver_warning\",\"message\":\"DEFERRED_RADIO_QUEUE_FULL\"}");
  }
}

bool sendPayload(int address, const String &p, uint32_t timeoutMs = 3000) {
  String command = "AT+SEND=" + String(address) + "," + String(p.length()) + "," + p;
  Serial.printf("{\"type\":\"receiver_tx_command\",\"address\":%d,\"payload\":\"%s\"}\n", address, p.c_str());
  lora.println(command);

  String line;
  uint32_t started = millis();
  while ((uint32_t)(millis() - started) < timeoutMs) {
    while (lora.available()) {
      char c = (char)lora.read();
      if (c == '\r' || c == '\n') {
        line.trim();
        if (!line.length()) continue;
        if (line == "+OK") return true;
        if (line.startsWith("+ERR")) {
          Serial.printf("{\"type\":\"receiver_tx_error\",\"address\":%d,\"response\":\"%s\"}\n", address, line.c_str());
          return false;
        }
        queueRadioLine(line);
        line = "";
      } else if (line.length() < 512) {
        line += c;
      } else {
        line = "";
      }
    }
    delay(1);
  }

  Serial.printf("{\"type\":\"receiver_tx_timeout\",\"address\":%d,\"payload\":\"%s\"}\n", address, p.c_str());
  return false;
}

bool allPongs() {
  for (uint8_t i = 0; i < NODE_COUNT; i++) {
    if (!currentNodes[i].pong) return false;
  }
  return true;
}

uint8_t pongCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < NODE_COUNT; i++) if (currentNodes[i].pong) n++;
  return n;
}

bool allStarted() {
  bool any = false;
  for (uint8_t i = 0; i < NODE_COUNT; i++) {
    if (currentNodes[i].pong) {
      any = true;
      if (!currentNodes[i].startAck) return false;
    }
  }
  return any;
}

bool allDone() {
  bool any = false;
  for (uint8_t i = 0; i < NODE_COUNT; i++) {
    if (currentNodes[i].startAck || currentNodes[i].rxTotal || currentNodes[i].done) {
      any = true;
      if (!currentNodes[i].done) return false;
    }
  }
  return any;
}

void copyNodeSummary(NodeSummary &out, const NodeStats &in, uint16_t target) {
  out.address = in.address;
  out.participated = in.startAck || in.rxTotal || in.done;
  out.completed = in.done;
  out.txKnown = in.txKnown;
  out.target = target;
  out.rxTotal = in.rxTotal;
  out.rxUnique = in.rxUnique;
  out.duplicates = in.duplicates;
  out.malformed = in.malformed;
  out.txAttempts = in.txAttempts;
  out.txAccepted = in.txAccepted;
  out.txErrors = in.txErrors;
  out.rssiSum = in.rssiSum;
  out.rssiMin = in.rssiMin;
  out.rssiMax = in.rssiMax;
  out.snrSum = in.snrSum;
  out.snrMin = in.snrMin;
  out.snrMax = in.snrMax;
  out.rxIntervalSumMs = in.rxIntervalSumMs;
  out.rxIntervalMinMs = in.rxIntervalMinMs;
  out.rxIntervalMaxMs = in.rxIntervalMaxMs;
  out.rxIntervalCount = in.rxIntervalCount;
}

void saveCurrentRun() {
  if (current < 0 || current >= runCount) return;
  for (uint8_t i = 0; i < NODE_COUNT; i++) {
    copyNodeSummary(runs[current].node[i], currentNodes[i], runs[current].target);
  }
}

void summaryNode(int runIndex, uint8_t n, const char *reason) {
  if (runIndex < 0 || runIndex >= runCount || n >= NODE_COUNT) return;
  const RunRecord &r = runs[runIndex];
  const NodeSummary &s = r.node[n];
  uint16_t missing = s.txKnown && s.txAttempts > s.rxUnique ? s.txAttempts - s.rxUnique : 0;
  float pdr = s.txKnown && s.txAttempts ? 100.0f * s.rxUnique / s.txAttempts : -1.0f;
  float mr = s.rxTotal ? (float)s.rssiSum / s.rxTotal : -999;
  float ms = s.rxTotal ? s.snrSum / s.rxTotal : -999;
  uint32_t dur = r.endMs >= r.startMs ? r.endMs - r.startMs : 0;
  Serial.printf(
    "{\"type\":\"run_summary\",\"session\":%lu,\"distance_m\":%.2f,\"node_id\":%u,\"target_packets\":%u,\"tx_attempts\":%u,\"tx_accepted\":%u,\"tx_errors\":%u,\"pdr_denominator\":\"tx_attempts\",\"tx_count_known\":%s,\"rx_total\":%u,\"rx_unique\":%u,\"duplicates\":%u,\"malformed\":%u,\"missing_packets\":%u,\"pdr_percent\":%.2f,\"mean_rssi_dbm\":%.2f,\"min_rssi_dbm\":%d,\"max_rssi_dbm\":%d,\"mean_snr_db\":%.2f,\"min_snr_db\":%d,\"max_snr_db\":%d,\"mean_rx_interarrival_ms\":%.2f,\"min_rx_interarrival_ms\":%lu,\"max_rx_interarrival_ms\":%lu,\"duration_ms\":%lu,\"participated\":%s,\"completed\":%s,\"reason\":\"%s\"}\n",
    (unsigned long)r.sid, r.distance, s.address, s.target,
    s.txAttempts, s.txAccepted, s.txErrors, s.txKnown ? "true" : "false",
    s.rxTotal, s.rxUnique, s.duplicates, s.malformed, missing, pdr, mr,
    s.rxTotal ? s.rssiMin : 0, s.rxTotal ? s.rssiMax : 0, ms,
    s.rxTotal ? s.snrMin : 0, s.rxTotal ? s.snrMax : 0,
    s.rxIntervalCount ? (double)s.rxIntervalSumMs / s.rxIntervalCount : 0.0,
    (unsigned long)(s.rxIntervalCount ? s.rxIntervalMinMs : 0),
    (unsigned long)s.rxIntervalMaxMs, (unsigned long)dur,
    s.participated ? "true" : "false", s.completed ? "true" : "false", reason
  );
}

void summary(int i, const char *reason) {
  for (uint8_t n = 0; n < NODE_COUNT; n++) summaryNode(i, n, reason);
}

void prompt() {
  event("ready_for_distance", "Configured sender addresses are 1,3,4. Enter distance_m,packet_count; type end to stop/print summary.");
}

void finish(const char *why) {
  if (current < 0) return;
  RunRecord &r = runs[current];
  if (r.completed) return;
  r.endMs = millis();
  r.completed = true;
  saveCurrentRun();
  summary(current, why);
  current = -1;
  state = WAIT_DISTANCE;
  stopPending = false;
  prompt();
}

void finalSummary() {
  Serial.println("{\"type\":\"final_summary_begin\"}");
  for (int i = 0; i < runCount; i++) summary(i, "final_report");
  Serial.printf("{\"type\":\"final_summary_end\",\"runs\":%u}\n", runCount);
}

void cancelCurrent(const char *reason) {
  if (current < 0) return;
  runs[current].endMs = millis();
  runs[current].completed = true;
  saveCurrentRun();
  summary(current, reason);
  current = -1;
  state = WAIT_DISTANCE;
  stopPending = false;
  prompt();
}

void beginStarts() {
  if (current < 0 || state != WAIT_PONG) return;
  if (!pongCount()) {
    event("handshake_failed", "No configured sender replied to PING.");
    cancelCurrent("no_sender_pong");
    return;
  }

  RunRecord &r = runs[current];
  uint32_t perNodeInterval = max((uint32_t)1, ADVERTISED_PACING_MS / (uint32_t)r.target);
  uint32_t slotCycle = max(perNodeInterval * (uint32_t)NODE_COUNT,
                           SLOT_SPACING_MS * (uint32_t)NODE_COUNT);
  for (uint8_t i = 0; i < NODE_COUNT; i++) {
    if (!currentNodes[i].pong) continue;
    String start = "START|" + String(r.sid) + "|" + String(r.target) + "|" +
                   String(ADVERTISED_PACING_MS) + "|" + String(START_DELAY_MS) + "|" +
                   String((uint32_t)i * SLOT_SPACING_MS) + "|" + String(slotCycle);
    sendPayload(currentNodes[i].address, start);
    currentNodes[i].startSent = true;
    delay(NODE_CONTROL_GAP_MS);
  }
  state = WAIT_ACK;
  stateStarted = millis();
  event("start_commands_sent", "All responding senders received a common delayed start and staggered slot offset.");
}

void startRun(float dist, uint16_t target) {
  if (runCount >= MAX_RUNS) {
    event("error", "Maximum stored runs reached; reset the receiver to clear RAM.");
    return;
  }

  int i = runCount++;
  memset(&runs[i], 0, sizeof(RunRecord));
  memset(currentNodes, 0, sizeof(currentNodes));
  RunRecord &r = runs[i];
  r.sid = nextSid++;
  if (!nextSid) nextSid = 1;
  r.distance = dist;
  r.target = target;
  r.startMs = millis();
  for (uint8_t n = 0; n < NODE_COUNT; n++) {
    currentNodes[n].address = SENDER_IDS[n];
    currentNodes[n].rssiMin = 999;
    currentNodes[n].rssiMax = -999;
    currentNodes[n].snrMin = 999;
    currentNodes[n].snrMax = -999;
  }

  current = i;
  state = WAIT_PONG;
  stateStarted = millis();
  stopPending = false;
  // Address 0 is the RYLR896 broadcast destination. Every configured sender
  // receives this one discovery packet and replies directly to address 2.
  sendPayload(DISCOVERY_ADDRESS, "PING|" + String(r.sid));
  Serial.printf("{\"type\":\"handshake_started\",\"session\":%lu,\"distance_m\":%.2f,\"target_packets\":%u,\"configured_nodes\":%u}\n",
                (unsigned long)r.sid, dist, target, NODE_COUNT);
}

void serialCommand(String cmd) {
  cmd.trim();
  if (!cmd.length()) return;
  String lower = cmd;
  lower.toLowerCase();

  if (lower == "end") {
    if ((state == ACTIVE || state == WAIT_ACK) && current >= 0) {
      for (uint8_t i = 0; i < NODE_COUNT; i++) {
        if (currentNodes[i].startAck && !currentNodes[i].done) {
          sendPayload(currentNodes[i].address, "STOP|" + String(runs[current].sid));
          delay(NODE_CONTROL_GAP_MS);
        }
      }
      stopPending = true;
      stopAt = millis();
      event("stop_requested", "STOP sent to every participating sender; waiting for per-node DONE messages.");
    } else if (state == WAIT_PONG) {
      event("cancelled", "Handshake cancelled by operator.");
      cancelCurrent("handshake_cancelled");
      finalSummary();
    } else {
      finalSummary();
    }
    return;
  }

  if (state != WAIT_DISTANCE || current >= 0) {
    event("input_ignored", "Wait for the current multi-node run to finish or type end.");
    return;
  }

  int c = cmd.indexOf(',');
  if (c < 0) {
    event("input_error", "Use distance_m,packet_count, for example 2,100; packet count must be 100..500.");
    return;
  }
  float dist = cmd.substring(0, c).toFloat();
  int n = cmd.substring(c + 1).toInt();
  if (dist <= 0 || n < 100 || n > 500) {
    event("input_error", "Distance must be positive and packet count must be 100..500.");
    return;
  }
  startRun(dist, (uint16_t)n);
}

void recordData(const String &p, int source, int rssi, int snr) {
  if (current < 0 || state != ACTIVE) return;
  int ni = nodeIndex(source);
  if (ni < 0) return;
  NodeStats &n = currentNodes[ni];
  RunRecord &r = runs[current];
  if ((uint32_t)part(p, 1).toInt() != r.sid) return;

  int payloadNode = part(p, 2).toInt();
  int seq = part(p, 3).toInt();
  if (payloadNode != source || seq < 1 || seq > 1000) {
    n.malformed++;
    return;
  }

  uint32_t rxNow = millis();
  uint32_t interarrivalMs = 0;
  if (n.lastRxMs) {
    interarrivalMs = rxNow - n.lastRxMs;
    n.rxIntervalSumMs += interarrivalMs;
    n.rxIntervalCount++;
    if (interarrivalMs < n.rxIntervalMinMs) n.rxIntervalMinMs = interarrivalMs;
    if (interarrivalMs > n.rxIntervalMaxMs) n.rxIntervalMaxMs = interarrivalMs;
  }
  n.lastRxMs = rxNow;
  n.rxTotal++;
  n.rssiSum += rssi;
  n.snrSum += snr;
  if (rssi < n.rssiMin) n.rssiMin = rssi;
  if (rssi > n.rssiMax) n.rssiMax = rssi;
  if (snr < n.snrMin) n.snrMin = snr;
  if (snr > n.snrMax) n.snrMax = snr;

  bool dup = n.seen[seq];
  if (dup) n.duplicates++;
  else {
    n.seen[seq] = true;
    n.rxUnique++;
  }

  float pressurePa = field(p, "P");
  float pressureHpa = isfinite(pressurePa) ? pressurePa / 100.0f : NAN;
  Serial.printf(
    "{\"type\":\"packet\",\"session\":%lu,\"distance_m\":%.2f,\"node_id\":%d,\"seq\":%d,\"temperature_c\":%.2f,\"pressure_hpa\":%.2f,\"humidity_percent\":%.2f,\"gas_resistance_ohm\":%.0f,\"mag_x\":%.2f,\"mag_y\":%.2f,\"mag_z\":%.2f,\"rssi_dbm\":%d,\"snr_db\":%d,\"rx_ms\":%lu,\"rx_elapsed_ms\":%lu,\"interarrival_ms\":%lu,\"duplicate\":%s}\n",
    (unsigned long)r.sid, r.distance, source, seq, field(p, "T"), pressureHpa,
    field(p, "H"), field(p, "G"), field(p, "MX"), field(p, "MY"), field(p, "MZ"),
    rssi, snr, (unsigned long)rxNow, (unsigned long)(rxNow - r.startMs),
    (unsigned long)interarrivalMs, dup ? "true" : "false");
}

void handleRadio(const String &line) {
  if (!line.startsWith("+RCV=")) return;
  Serial.printf("{\"type\":\"receiver_radio_rx\",\"line\":\"%s\"}\n", line.c_str());
  int source = rcvSource(line);
  int ni = nodeIndex(source);
  if (ni < 0) return;
  String p = rcvPayload(line);
  if (!p.length() || current < 0) return;

  if (p.startsWith("PONG|")) {
    uint32_t sid = (uint32_t)part(p, 1).toInt();
    int payloadNode = part(p, 2).toInt();
    if (state == WAIT_PONG && sid == runs[current].sid && (payloadNode == 0 || payloadNode == source)) {
      currentNodes[ni].pong = true;
      if (allPongs()) beginStarts();
    }
    return;
  }

  if (p.startsWith("START_ACK|")) {
    uint32_t sid = (uint32_t)part(p, 1).toInt();
    if ((state == WAIT_ACK || state == ACTIVE) && sid == runs[current].sid) {
      currentNodes[ni].startAck = true;
      if (state == WAIT_ACK) {
        state = ACTIVE;
        stateStarted = millis();
        runs[current].startMs = millis();
        event("test_started", "Multi-node packet run started; receiver tracks each sender separately.");
      }
    }
    return;
  }

  if (p.startsWith("DATA|")) {
    recordData(p, source, rcvRssi(line), rcvSnr(line));
    return;
  }

  if (p.startsWith("DONE|")) {
    uint32_t sid = (uint32_t)part(p, 1).toInt();
    if ((state == ACTIVE || state == WAIT_ACK) && sid == runs[current].sid) {
      NodeStats &n = currentNodes[ni];
      n.txAttempts = (uint16_t)part(p, 2).toInt();
      n.txAccepted = (uint16_t)part(p, 3).toInt();
      n.txErrors = (uint16_t)part(p, 4).toInt();
      n.txKnown = true;
      n.done = true;
      if (allDone()) {
        bool wasStop = stopPending;
        finish(wasStop ? "operator_stop" : "all_senders_done");
        if (wasStop) finalSummary();
      }
    }
  }
}

void readRadio() {
  while (deferredRadioCount) {
    String queued = deferredRadioLines[0];
    for (uint8_t i = 1; i < deferredRadioCount; i++) deferredRadioLines[i - 1] = deferredRadioLines[i];
    deferredRadioCount--;
    handleRadio(queued);
  }

  while (lora.available()) {
    char c = (char)lora.read();
    if (c == '\r') continue;
    if (c == '\n') {
      radioLine.trim();
      if (radioLine.length()) handleRadio(radioLine);
      radioLine = "";
    } else if (radioLine.length() < 512) radioLine += c;
    else radioLine = "";
  }
}

void readUsb() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      serialCommand(usbLine);
      usbLine = "";
    } else if (usbLine.length() < 100) usbLine += c;
  }
}

void setup() {
  Serial.begin(115200);
  lora.begin(LORA_BAUD, SERIAL_8N1, RX_PIN, TX_PIN);
  delay(800);
  lora.println("AT+ADDRESS=" + String(MY_ADDRESS));
  delay(250);
  while (lora.available()) lora.read();
  lora.println("AT+NETWORKID=10");
  delay(250);
  while (lora.available()) lora.read();
  queryRadio("AT+ADDRESS?");
  queryRadio("AT+NETWORKID?");
  queryRadio("AT+BAND?");
  queryRadio("AT+PARAMETER?");
  Serial.printf("{\"type\":\"receiver_ready\",\"address\":%d,\"network_id\":10,\"configured_nodes\":%u,\"serial_baud\":115200}\n", MY_ADDRESS, NODE_COUNT);
  prompt();
}

void loop() {
  readRadio();
  readUsb();

  if (state == WAIT_PONG && current >= 0 && (uint32_t)(millis() - stateStarted) > HANDSHAKE_MS) {
    if (pongCount()) {
      event("handshake_partial", "Only responding senders will participate in this run.");
      beginStarts();
    } else {
      event("handshake_timeout", "No matching PONG received; check sender addresses and network ID.");
      cancelCurrent("timeout_waiting_for_pong");
    }
  }

  if (state == WAIT_ACK && current >= 0 && (uint32_t)(millis() - stateStarted) > HANDSHAKE_MS) {
    if (allStarted()) {
      state = ACTIVE;
      runs[current].startMs = millis();
      event("test_started_partial", "At least one sender acknowledged START; receiver will accept all matching DATA packets.");
    } else {
      event("start_ack_timeout", "No sender acknowledged START.");
      cancelCurrent("timeout_waiting_for_start_ack");
    }
  }

  if (state == ACTIVE && current >= 0 && (uint32_t)(millis() - runs[current].startMs) > RUN_SAFETY_TIMEOUT_MS) finish("receiver_safety_timeout");
  if (stopPending && current >= 0 && (uint32_t)(millis() - stopAt) > 6000) {
    finish("operator_end_timeout");
    finalSummary();
  }
}
