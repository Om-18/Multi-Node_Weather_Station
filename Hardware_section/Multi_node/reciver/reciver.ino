/*
  Multi-node LoRa test receiver - ESP32 Dev Module + RYLR896

  Configure SENDER_IDS to match the unique AT+ADDRESS value used by each
  sender. The receiver itself uses address 2. All radios must share the same
  NETWORKID, BAND, and PARAMETER.

  PC USB serial: 115200 baud. Sensor packets are emitted as one JSON object
  per line using the field names expected by the laptop Python receiver.
  The receiver auto-starts at distance 0 and repeats 500-packet batches.

  PC UART: The USB serial connection carries newline-delimited JSON output
  and accepts the existing distance_m,packet_count / end commands.

  The receiver handshakes with configured senders one at a time using
  unicast PING/PONG messages, then grants one DATA transmission at a time
  and keeps separate statistics for each node.
*/
#include <Arduino.h>
#include <math.h>

HardwareSerial lora(2);
HardwareSerial &pcUart = Serial;
static const int RX_PIN = 16;
static const int TX_PIN = 17;
static const int MY_ADDRESS = 2;
static const uint32_t LORA_BAUD = 115200;
static const uint32_t PC_UART_BAUD = 115200;
static const uint32_t ADVERTISED_PACING_MS = 60000;
static const uint32_t HANDSHAKE_MS = 8000;
static const uint32_t RUN_SAFETY_TIMEOUT_MS = 45UL * 60UL * 1000UL;
static const uint32_t START_DELAY_MS = 12000;
static const uint32_t SLOT_SPACING_MS = 300;
static const uint32_t NODE_CONTROL_GAP_MS = 120;
static const uint32_t DATA_TIMEOUT_MS = 12000;
static const uint32_t STOP_TIMEOUT_MS = 30000;
static const uint32_t GRANT_ACK_TIMEOUT_MS = 5000;
static const uint8_t MAX_GRANT_RETRIES = 2;
static const uint8_t MAX_RUNS = 20;
static const float AUTO_DISTANCE_M = 0.0f;
static const uint16_t AUTO_BATCH_PACKETS = 500;
static const uint32_t AUTO_RESTART_DELAY_MS = 500;

static const uint8_t SENDER_IDS[] = {1, 3};
static const uint8_t NODE_COUNT = sizeof(SENDER_IDS) / sizeof(SENDER_IDS[0]);
static_assert(NODE_COUNT <= 8, "Keep NODE_COUNT at or below 8");

struct NodeStats {
  uint8_t address;
  uint8_t discoveryAttempts;
  bool pong, startSent, startAck, done;
  bool seen[1001];
  uint16_t rxTotal, rxUnique, duplicates, malformed;
  uint16_t txAttempts, txAccepted, txErrors;
  uint16_t tokenSlotsIssued;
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
  uint16_t tokenSlotsIssued;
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

enum State { WAIT_DISTANCE, WAIT_PONG, WAIT_ACK, ACTIVE, WAIT_DONE };
State state = WAIT_DISTANCE;
bool stopPending = false;
uint32_t stateStarted = 0, stopAt = 0;
bool autoRestartPending = false;
uint32_t autoRestartAt = 0;
uint8_t discoveryIndex = 0;
bool discoveryRetrySent = false;
uint8_t startIndex = 0;
bool startRetrySent = false;
bool startSequenceActive = false;
uint32_t commonStartAt = 0;
uint32_t startSlotCycle = 0;
uint16_t nextTokenSeq[NODE_COUNT];
uint8_t tokenNodeIndex = 0;
bool tokenRunActive = false;
bool tokenWaiting = false;
bool grantAckReceived = false;
uint8_t grantAttempts = 0;
uint32_t tokenDeadline = 0;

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
          pcUart.printf("{\"type\":\"radio_query\",\"command\":\"%s\",\"response\":\"%s\"}\n", command, line.c_str());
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
  pcUart.printf("{\"type\":\"event\",\"event\":\"%s\",\"message\":\"%s\"}\n", name, msg);
}

void queueRadioLine(const String &line) {
  if (!line.startsWith("+RCV=")) return;
  if (deferredRadioCount < 8) {
    deferredRadioLines[deferredRadioCount++] = line;
  } else {
    pcUart.println("{\"type\":\"receiver_warning\",\"message\":\"DEFERRED_RADIO_QUEUE_FULL\"}");
  }
}

bool sendPayload(int address, const String &p, uint32_t timeoutMs = 3000) {
  String command = "AT+SEND=" + String(address) + "," + String(p.length()) + "," + p;
  pcUart.printf("{\"type\":\"receiver_tx_command\",\"address\":%d,\"payload\":\"%s\"}\n", address, p.c_str());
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
          pcUart.printf("{\"type\":\"receiver_tx_error\",\"address\":%d,\"response\":\"%s\"}\n", address, line.c_str());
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

  pcUart.printf("{\"type\":\"receiver_tx_timeout\",\"address\":%d,\"payload\":\"%s\"}\n", address, p.c_str());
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
  out.tokenSlotsIssued = in.tokenSlotsIssued;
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
  uint16_t missing = s.tokenSlotsIssued > s.rxUnique ? s.tokenSlotsIssued - s.rxUnique : 0;
  float slotPdr = s.tokenSlotsIssued ? 100.0f * s.rxUnique / s.tokenSlotsIssued : -1.0f;
  float attemptSuccess = s.txKnown && s.txAttempts ? 100.0f * s.rxUnique / s.txAttempts : -1.0f;
  float mr = s.rxTotal ? (float)s.rssiSum / s.rxTotal : -999;
  float ms = s.rxTotal ? s.snrSum / s.rxTotal : -999;
  uint32_t dur = r.endMs >= r.startMs ? r.endMs - r.startMs : 0;
  pcUart.printf(
    "{\"type\":\"run_summary\",\"session\":%lu,\"distance_m\":%.2f,\"node_id\":%u,\"target_packets\":%u,\"token_slots_issued\":%u,\"tx_attempts\":%u,\"tx_accepted\":%u,\"tx_errors\":%u,\"tx_count_known\":%s,\"rx_total\":%u,\"rx_unique\":%u,\"duplicates\":%u,\"malformed\":%u,\"missing_packets\":%u,\"pdr_denominator\":\"token_slots_issued\",\"pdr_percent\":%.2f,\"attempt_success_percent\":%.2f,\"mean_rssi_dbm\":%.2f,\"min_rssi_dbm\":%d,\"max_rssi_dbm\":%d,\"mean_snr_db\":%.2f,\"min_snr_db\":%d,\"max_snr_db\":%d,\"mean_rx_interarrival_ms\":%.2f,\"min_rx_interarrival_ms\":%lu,\"max_rx_interarrival_ms\":%lu,\"duration_ms\":%lu,\"participated\":%s,\"completed\":%s,\"reason\":\"%s\"}\n",
    (unsigned long)r.sid, r.distance, s.address, s.target,
    s.tokenSlotsIssued, s.txAttempts, s.txAccepted, s.txErrors, s.txKnown ? "true" : "false",
    s.rxTotal, s.rxUnique, s.duplicates, s.malformed, missing, slotPdr, attemptSuccess, mr,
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
  event("automatic_mode", "Distance is set to 0 m; 500-packet sender batches restart automatically.");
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
  startSequenceActive = false;
  tokenRunActive = false;
  tokenWaiting = false;
  prompt();
  autoRestartPending = true;
  autoRestartAt = millis() + AUTO_RESTART_DELAY_MS;
}

void finalSummary() {
  pcUart.println("{\"type\":\"final_summary_begin\"}");
  for (int i = 0; i < runCount; i++) summary(i, "final_report");
  pcUart.printf("{\"type\":\"final_summary_end\",\"runs\":%u}\n", runCount);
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
  startSequenceActive = false;
  tokenRunActive = false;
  tokenWaiting = false;
  prompt();
  autoRestartPending = true;
  autoRestartAt = millis() + AUTO_RESTART_DELAY_MS;
}

void beginStarts();
void startNextStart();
void beginTokenRun();
void sendCurrentGrant();
void sendNextToken();
void finishTokenRun();

void startNextDiscovery() {
  if (current < 0 || state != WAIT_PONG) return;

  while (discoveryIndex < NODE_COUNT && currentNodes[discoveryIndex].pong) {
    discoveryIndex++;
  }

  if (discoveryIndex >= NODE_COUNT) {
    beginStarts();
    return;
  }

  uint8_t node = discoveryIndex;
  currentNodes[node].discoveryAttempts++;
  sendPayload(currentNodes[node].address, "PING|" + String(runs[current].sid));
  stateStarted = millis();
  pcUart.printf("{\"type\":\"discovery_ping_sent\",\"session\":%lu,\"node_id\":%u,\"attempt\":%u}\n",
                (unsigned long)runs[current].sid,
                currentNodes[node].address,
                currentNodes[node].discoveryAttempts);
}

void startNextStart() {
  if (current < 0 || !startSequenceActive ||
      (state != WAIT_ACK && state != ACTIVE)) return;

  while (startIndex < NODE_COUNT &&
         (!currentNodes[startIndex].pong || currentNodes[startIndex].startAck)) {
    startIndex++;
  }

  if (startIndex >= NODE_COUNT) {
    startSequenceActive = false;
    if (state == WAIT_ACK) {
      if (allStarted()) {
        state = ACTIVE;
        runs[current].startMs = millis();
        event("test_started_partial", "At least one sender acknowledged START; receiver will accept all matching DATA packets.");
      } else {
        cancelCurrent("timeout_waiting_for_start_ack");
        return;
      }
    }
    beginTokenRun();
    return;
  }

  uint32_t now = millis();
  if ((int32_t)(commonStartAt - now) <= 0) {
    commonStartAt = now + START_DELAY_MS;
  }
  uint32_t remainingDelay = commonStartAt - now;
  RunRecord &r = runs[current];
  String start = "START|" + String(r.sid) + "|" + String(r.target) + "|" +
                 String(ADVERTISED_PACING_MS) + "|" + String(remainingDelay) + "|" +
                 String((uint32_t)startIndex * SLOT_SPACING_MS) + "|" + String(startSlotCycle);
  sendPayload(currentNodes[startIndex].address, start);
  currentNodes[startIndex].startSent = true;
  stateStarted = millis();
  pcUart.printf("{\"type\":\"start_command_sent\",\"session\":%lu,\"node_id\":%u}\n",
                (unsigned long)r.sid, currentNodes[startIndex].address);
}

void beginStarts() {
  if (current < 0 || state != WAIT_PONG) return;
  if (!pongCount()) {
    event("handshake_failed", "No configured sender replied to PING.");
    cancelCurrent("no_sender_pong");
    return;
  }

  if (pongCount() < NODE_COUNT) {
    event("handshake_partial", "Only responding senders will participate in this run.");
  }

  RunRecord &r = runs[current];
  uint32_t perNodeInterval = max((uint32_t)1, ADVERTISED_PACING_MS / (uint32_t)r.target);
  startSlotCycle = max(perNodeInterval * (uint32_t)NODE_COUNT,
                       SLOT_SPACING_MS * (uint32_t)NODE_COUNT);
  startIndex = 0;
  startRetrySent = false;
  startSequenceActive = true;
  commonStartAt = millis() + START_DELAY_MS;
  state = WAIT_ACK;
  startNextStart();
  event("start_sequence_started", "Responding senders will receive START one at a time with a common future start time.");
}

void beginTokenRun() {
  if (current < 0) return;
  for (uint8_t i = 0; i < NODE_COUNT; i++) nextTokenSeq[i] = 1;
  tokenNodeIndex = 0;
  tokenWaiting = false;
  grantAckReceived = false;
  grantAttempts = 0;
  tokenRunActive = true;
  if (runs[current].startMs == 0) runs[current].startMs = millis();
  state = ACTIVE;
  event("token_run_started", "Receiver-controlled token scheduling is active; only the granted sender may transmit DATA.");
  sendNextToken();
}

void sendNextToken() {
  if (current < 0 || !tokenRunActive || tokenWaiting) return;
  RunRecord &r = runs[current];

  for (uint8_t offset = 0; offset < NODE_COUNT; offset++) {
    uint8_t i = (tokenNodeIndex + offset) % NODE_COUNT;
    if (currentNodes[i].startAck && nextTokenSeq[i] <= r.target) {
      tokenNodeIndex = i;
      uint16_t seq = nextTokenSeq[i];
      currentNodes[i].tokenSlotsIssued++;
      tokenWaiting = true;
      grantAckReceived = false;
      grantAttempts = 0;
      sendCurrentGrant();
      return;
    }
  }

  finishTokenRun();
}

void sendCurrentGrant() {
  if (current < 0 || !tokenRunActive || !tokenWaiting) return;
  RunRecord &r = runs[current];
  uint16_t seq = nextTokenSeq[tokenNodeIndex];
  String grant = "GRANT|" + String(r.sid) + "|" + String(seq) + "|" + String(currentNodes[tokenNodeIndex].address);
  sendPayload(currentNodes[tokenNodeIndex].address, grant);
  grantAttempts++;
  tokenDeadline = millis() + (grantAckReceived ? DATA_TIMEOUT_MS : GRANT_ACK_TIMEOUT_MS);
  pcUart.printf("{\"type\":\"token_grant_sent\",\"session\":%lu,\"node_id\":%u,\"seq\":%u,\"attempt\":%u}\n",
                (unsigned long)r.sid, currentNodes[tokenNodeIndex].address, seq, grantAttempts);
}

void finishTokenRun() {
  if (current < 0 || !tokenRunActive) return;
  tokenRunActive = false;
  tokenWaiting = false;
  grantAckReceived = false;
  grantAttempts = 0;
  state = WAIT_DONE;
  stopPending = true;
  stopAt = millis();
  for (uint8_t i = 0; i < NODE_COUNT; i++) {
    if (currentNodes[i].startAck && !currentNodes[i].done) {
      sendPayload(currentNodes[i].address, "STOP|" + String(runs[current].sid));
      delay(NODE_CONTROL_GAP_MS);
    }
  }
  event("token_run_complete", "All token grants were issued; waiting for sender DONE messages.");
}

void startRun(float dist, uint16_t target) {
  if (runCount >= MAX_RUNS) {
    // Run summaries have already been sent to the PC; recycle the local history.
    memset(runs, 0, sizeof(runs));
    runCount = 0;
  }

  int i = runCount++;
  memset(&runs[i], 0, sizeof(RunRecord));
  memset(currentNodes, 0, sizeof(currentNodes));
  RunRecord &r = runs[i];
  r.sid = nextSid++;
  if (!nextSid) nextSid = 1;
  r.distance = dist;
  r.target = target;
  r.startMs = 0;
  for (uint8_t n = 0; n < NODE_COUNT; n++) {
    currentNodes[n].address = SENDER_IDS[n];
    currentNodes[n].rssiMin = 999;
    currentNodes[n].rssiMax = -999;
    currentNodes[n].snrMin = 999;
    currentNodes[n].snrMax = -999;
    currentNodes[n].rxIntervalMinMs = UINT32_MAX;
  }

  current = i;
  state = WAIT_PONG;
  stateStarted = millis();
  stopPending = false;
  discoveryIndex = 0;
  discoveryRetrySent = false;
  startNextDiscovery();
  pcUart.printf("{\"type\":\"handshake_started\",\"session\":%lu,\"distance_m\":%.2f,\"target_packets\":%u,\"configured_nodes\":%u}\n",
                (unsigned long)r.sid, dist, target, NODE_COUNT);
}

void serialCommand(String cmd) {
  cmd.trim();
  if (!cmd.length()) return;
  String lower = cmd;
  lower.toLowerCase();

  if (lower == "end") {
    if ((state == ACTIVE || state == WAIT_ACK || state == WAIT_DONE) && current >= 0) {
      if (tokenRunActive) {
        finishTokenRun();
      } else {
        for (uint8_t i = 0; i < NODE_COUNT; i++) {
          if (currentNodes[i].startAck && !currentNodes[i].done) {
            sendPayload(currentNodes[i].address, "STOP|" + String(runs[current].sid));
            delay(NODE_CONTROL_GAP_MS);
          }
        }
        state = WAIT_DONE;
        stopPending = true;
        stopAt = millis();
      }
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
    event("input_error", "Use distance_m,packet_count, for example 2,10; packet count must be 10..500 in steps of 10.");
    return;
  }
  float dist = cmd.substring(0, c).toFloat();
  int n = cmd.substring(c + 1).toInt();
  if (dist <= 0 || n < 10 || n > 500 || (n % 10) != 0) {
    event("input_error", "Distance must be positive and packet count must be 10..500 in steps of 10.");
    return;
  }
  startRun(dist, (uint16_t)n);
}

void recordData(const String &p, int source, int rssi, int snr) {
  if (current < 0 || (state != WAIT_ACK && state != ACTIVE)) return;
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
  if (state == WAIT_ACK && !n.startAck) {
    // DATA proves that the sender started even if START_ACK was lost.
    n.startAck = true;
    if (r.startMs == 0) {
      r.startMs = rxNow;
      state = ACTIVE;
      event("test_started_from_data", "Sender DATA received; treating the missing START_ACK as implicit acknowledgement.");
    }
    if (startSequenceActive && (uint8_t)ni == startIndex) {
      startIndex++;
      startRetrySent = false;
      startNextStart();
    }
  }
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

  float pressureHpa = field(p, "P");
  pcUart.printf(
    "{\"nodeId\":%d,\"sequence\":%d,\"temperature\":%.2f,\"pressure\":%.2f,\"humidity\":%.2f,\"gasResistance\":%.0f,\"magnetic\":{\"x\":%.2f,\"y\":%.2f,\"z\":%.2f},\"timestamp\":%lu,\"dataReceived\":true}\n",
    source, seq, field(p, "T"), pressureHpa, field(p, "H"), field(p, "G"),
    field(p, "MX"), field(p, "MY"), field(p, "MZ"), (unsigned long)rxNow);
}

void handleRadio(const String &line) {
  if (!line.startsWith("+RCV=")) return;
  pcUart.printf("{\"type\":\"receiver_radio_rx\",\"line\":\"%s\"}\n", line.c_str());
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
      if ((uint8_t)ni == discoveryIndex) {
        discoveryIndex++;
        discoveryRetrySent = false;
        startNextDiscovery();
      }
    }
    return;
  }

  if (p.startsWith("START_ACK|")) {
    uint32_t sid = (uint32_t)part(p, 1).toInt();
    if ((state == WAIT_ACK || state == ACTIVE) && sid == runs[current].sid) {
      currentNodes[ni].startAck = true;
      if (runs[current].startMs == 0) {
        runs[current].startMs = millis();
      }
      if (state == WAIT_ACK) {
        state = ACTIVE;
        stateStarted = millis();
        event("test_started", "Multi-node packet run started; receiver tracks each sender separately.");
      }
      if (startSequenceActive && (uint8_t)ni == startIndex) {
        startIndex++;
        startRetrySent = false;
        startNextStart();
      }
    }
    return;
  }

  if (p.startsWith("GRANT_ACK|")) {
    uint32_t sid = (uint32_t)part(p, 1).toInt();
    int payloadNode = part(p, 2).toInt();
    int seq = part(p, 3).toInt();
    if (tokenRunActive && tokenWaiting && sid == runs[current].sid &&
        source == currentNodes[tokenNodeIndex].address &&
        payloadNode == source && seq == nextTokenSeq[tokenNodeIndex]) {
      grantAckReceived = true;
      tokenDeadline = millis() + DATA_TIMEOUT_MS;
      pcUart.printf("{\"type\":\"grant_ack_received\",\"session\":%lu,\"node_id\":%d,\"seq\":%d}\n",
                    (unsigned long)sid, source, seq);
    }
    return;
  }

  if (p.startsWith("DATA|")) {
    if (tokenRunActive) {
      int seq = part(p, 3).toInt();
      if (!tokenWaiting || ni != tokenNodeIndex || seq != nextTokenSeq[ni]) {
        currentNodes[ni].malformed++;
        pcUart.printf("{\"type\":\"token_data_rejected\",\"session\":%lu,\"node_id\":%d,\"seq\":%d}\n",
                      (unsigned long)runs[current].sid, source, seq);
        return;
      }
      recordData(p, source, rcvRssi(line), rcvSnr(line));
      sendPayload(source, "DATA_ACK|" + String(runs[current].sid) + "|" + String(source) + "|" + String(seq));
      tokenWaiting = false;
      grantAckReceived = false;
      grantAttempts = 0;
      nextTokenSeq[ni]++;
      tokenNodeIndex = (ni + 1) % NODE_COUNT;
      sendNextToken();
      return;
    }
    recordData(p, source, rcvRssi(line), rcvSnr(line));
    return;
  }

  if (p.startsWith("DONE|")) {
    uint32_t sid = (uint32_t)part(p, 1).toInt();
    if ((state == ACTIVE || state == WAIT_ACK || state == WAIT_DONE) && sid == runs[current].sid) {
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
  while (pcUart.available()) {
    char c = (char)pcUart.read();
    if (c == '\r') continue;
    if (c == '\n') {
      serialCommand(usbLine);
      usbLine = "";
    } else if (usbLine.length() < 100) usbLine += c;
  }
}

void setup() {
  pcUart.begin(PC_UART_BAUD);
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
  pcUart.printf("{\"type\":\"receiver_ready\",\"address\":%d,\"network_id\":10,\"configured_nodes\":%u,\"serial_baud\":115200}\n", MY_ADDRESS, NODE_COUNT);
  prompt();
  startRun(AUTO_DISTANCE_M, AUTO_BATCH_PACKETS);
}

void loop() {
  readRadio();
  readUsb();

  if (state == WAIT_PONG && current >= 0 && (uint32_t)(millis() - stateStarted) > HANDSHAKE_MS) {
    if (discoveryIndex >= NODE_COUNT) {
      beginStarts();
    } else if (currentNodes[discoveryIndex].pong) {
      discoveryIndex++;
      discoveryRetrySent = false;
      startNextDiscovery();
    } else if (!discoveryRetrySent) {
      discoveryRetrySent = true;
      pcUart.printf("{\"type\":\"discovery_retry\",\"session\":%lu,\"node_id\":%u}\n",
                    (unsigned long)runs[current].sid,
                    currentNodes[discoveryIndex].address);
      startNextDiscovery();
    } else {
      pcUart.printf("{\"type\":\"discovery_node_timeout\",\"session\":%lu,\"node_id\":%u}\n",
                    (unsigned long)runs[current].sid,
                    currentNodes[discoveryIndex].address);
      discoveryIndex++;
      discoveryRetrySent = false;
      startNextDiscovery();
    }
  }

  if (startSequenceActive && current >= 0 &&
      (state == WAIT_ACK || state == ACTIVE) &&
      (uint32_t)(millis() - stateStarted) > HANDSHAKE_MS) {
    if (startIndex >= NODE_COUNT) {
      startNextStart();
    } else if (currentNodes[startIndex].startAck) {
      startIndex++;
      startRetrySent = false;
      startNextStart();
    } else if (!startRetrySent) {
      startRetrySent = true;
      pcUart.printf("{\"type\":\"start_retry\",\"session\":%lu,\"node_id\":%u}\n",
                    (unsigned long)runs[current].sid,
                    currentNodes[startIndex].address);
      startNextStart();
    } else {
      pcUart.printf("{\"type\":\"start_node_timeout\",\"session\":%lu,\"node_id\":%u}\n",
                    (unsigned long)runs[current].sid,
                    currentNodes[startIndex].address);
      startIndex++;
      startRetrySent = false;
      startNextStart();
    }
  }

  if (tokenRunActive && tokenWaiting && current >= 0 &&
      (int32_t)(millis() - tokenDeadline) >= 0) {
    uint8_t node = tokenNodeIndex;
    uint16_t seq = nextTokenSeq[node];
    if (grantAttempts < MAX_GRANT_RETRIES) {
      bool dataWasExpected = grantAckReceived;
      grantAckReceived = false;
      pcUart.printf("{\"type\":\"%s\",\"session\":%lu,\"node_id\":%u,\"seq\":%u}\n",
                    dataWasExpected ? "token_data_retry" : "token_grant_retry",
                    (unsigned long)runs[current].sid, currentNodes[node].address, seq);
      sendCurrentGrant();
    } else {
      pcUart.printf("{\"type\":\"token_data_timeout\",\"session\":%lu,\"node_id\":%u,\"seq\":%u}\n",
                    (unsigned long)runs[current].sid, currentNodes[node].address, seq);
      tokenWaiting = false;
      grantAckReceived = false;
      grantAttempts = 0;
      nextTokenSeq[node]++;
      tokenNodeIndex = (node + 1) % NODE_COUNT;
      sendNextToken();
    }
  }

  if (state == ACTIVE && current >= 0 && (uint32_t)(millis() - runs[current].startMs) > RUN_SAFETY_TIMEOUT_MS) finish("receiver_safety_timeout");
  if (stopPending && current >= 0 && (uint32_t)(millis() - stopAt) > STOP_TIMEOUT_MS) {
    finish("operator_end_timeout");
    finalSummary();
  }

  if (autoRestartPending && current < 0 &&
      (int32_t)(millis() - autoRestartAt) >= 0) {
    autoRestartPending = false;
    startRun(AUTO_DISTANCE_M, AUTO_BATCH_PACKETS);
  }
}
