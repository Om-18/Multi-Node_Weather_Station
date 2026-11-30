# MWMS Token-Based Communication Protocol
## Detailed architecture, message flow, packet structure, state machines, and implementation notes

**Project:** MWMS — Multi-parameter Weather Monitoring System  
**Document status:** Established architecture with proposed implementation details pending firmware validation.

> **Status distinction:** The central-coordinator/token-polling architecture and hardware data path reflect prior MWMS discussions. Packet fields, ACK/NACK formats, retry rules, timeout values, and state-machine details below are proposed specifications to make the design implementable. They must not be described as experimentally verified until implemented and tested.

## 1. Purpose

MWMS uses LoRa to collect environmental and magnetic-field readings from multiple distributed sensor nodes at a central receiver. A token-based medium-access mechanism organizes transmissions so that cooperating nodes do not all transmit at once.

**Core rule:** A sensor node may transmit its measurement packet only after receiving a valid transmission token from the coordinator.

The coordinator selects a node, grants it permission to transmit, receives and validates its packet, and then schedules the next node. This is a centrally controlled polling/token-grant design; nodes do not pass the token directly to one another.

This document specifies the architecture, roles, message flow, proposed packet formats, addressing, timing, acknowledgements, retries, recovery, logging, testing, and performance metrics.

## 2. System architecture

### 2.1 Hardware and data path

| Element | Hardware / role | Responsibility |
|---|---|---|
| Sensor node | ESP32-WROOM-32, DPS310, BME680, TLV493D, RYLR896 | Acquire readings, construct packets, transmit only when authorized |
| Coordinator / gateway | Central node with LoRa communication capability | Maintain node schedule, grant tokens, receive and validate packets |
| Receiver | ESP32-S3 in the current receiver arrangement | Receive/parse radio data and forward it over USB serial |
| Laptop | Python application | Parse, log, process and visualize measurements |

**Established project data path:**

`DPS310 + BME680 + TLV493D → ESP32-WROOM-32 → RYLR896 LoRa → ESP32-S3 receiver → USB serial → laptop / Python`

The coordinator function must be mapped clearly to the final physical gateway hardware and firmware. The design requires the coordinator to transmit token grants as well as receive node data.

### 2.2 Sensor-node responsibilities

Each node should:
1. Have a unique logical node ID and corresponding radio address.
2. Initialize its sensors and RYLR896.
3. Acquire readings at the configured sampling interval.
4. Store the latest valid sample.
5. Listen for a token grant addressed to itself.
6. Validate the network, destination, cycle and token identifiers.
7. Transmit only while holding a valid token.
8. Wait for an acknowledgement or slot completion.
9. Retry only according to the configured policy.
10. Return to listening mode.

A node must not send periodic sensor data spontaneously while token-controlled operation is active.

### 2.3 Coordinator responsibilities

The coordinator should:
1. Maintain a registered-node table and transmission order.
2. Select one node at a time.
3. Issue a token grant.
4. Open a receive window for that node.
5. Validate the received packet.
6. Send an acknowledgement or failure response.
7. Record node ID, packet sequence, receive time and available radio metrics.
8. Handle timeouts, duplicates and stale packets.
9. Advance to the next scheduled node.
10. Start the next polling cycle.

## 3. Why token-based communication is used

LoRa is a shared wireless medium. If nodes transmit on the same channel at overlapping times, packets may collide or become undecodable. Uncoordinated transmission can cause packet loss, retransmissions, unpredictable reception and uneven access.

Token-based access reduces this risk by making transmission permission explicit and sequential.

### 3.1 Basic operating sequence

1. The coordinator selects the next node.
2. It sends a token grant addressed to that node.
3. The selected node validates the grant.
4. The node transmits its sensor-data packet.
5. The coordinator receives and validates the packet.
6. The coordinator acknowledges the packet or records a timeout/failure.
7. The coordinator grants the next node permission.

The token is a logical permission, not a physical object and not a sensor-data packet.

### 3.2 What the token does and does not guarantee

The mechanism is designed to prevent normal, cooperative MWMS nodes from transmitting simultaneously. It cannot guarantee freedom from all radio collisions. External transmitters, interference, malfunctioning nodes, stale grants, firmware errors and propagation effects may still cause packet loss.

Describe the system as a coordinated access mechanism intended to reduce node-to-node collisions, not as an absolute collision-prevention guarantee.

## 4. Network identity and node addressing

### 4.1 Unique node identity

Each node should have a unique `node_id`. Illustrative assignments:

| Example ID | Meaning |
|---|---|
| `01` | Sensor node 1 |
| `02` | Sensor node 2 |
| `03` | Sensor node 3 |
| `04` | Sensor node 4 |

These are examples; actual IDs must match deployed hardware. Each RYLR896 module also has a radio address. The coordinator's node table should map the logical ID to the module address.

### 4.2 Network ID and radio configuration

A network identifier distinguishes MWMS traffic from other configured networks.

Previously discussed RYLR896 configuration values included:

```text
AT+NETWORKID=10
AT+ADDRESS=1
AT+BAND=915000000
AT+PARAMETER=12,7,1,4
```

These are historical configuration values, not a final deployment recommendation. Each module requires an appropriate unique address. The frequency must be checked against the exact module variant and applicable Indian spectrum regulations before deployment. Do not assume a previously used frequency is automatically permitted.

### 4.3 Addressing rules

**Proposed specification:**
- Every token grant identifies exactly one destination node.
- Every data packet identifies its sender.
- The coordinator accepts a data packet only if its sender matches the node currently authorized by the token.
- A packet from another node during the current slot is rejected or logged as unauthorized.
- A broadcast announcement, if used, does not authorize all nodes to transmit.

## 5. Token lifecycle and polling cycle

### 5.1 Token lifecycle

`CREATED → GRANTED → ACCEPTED BY NODE → DATA TRANSMISSION → VALIDATED / TIMEOUT → CLOSED`

The coordinator controls the lifecycle. Each token should have a unique identifier so that delayed packets and old grants cannot be mistaken for current authorization.

### 5.2 Example three-node cycle

Assume Node 01, Node 02 and Node 03:

1. Coordinator begins a polling cycle.
2. Coordinator grants a token to Node 01.
3. Node 01 transmits its data packet.
4. Coordinator validates and acknowledges it.
5. Coordinator grants a token to Node 02.
6. Node 02 transmits its data packet.
7. Coordinator validates and acknowledges it.
8. Coordinator grants a token to Node 03.
9. Node 03 transmits its data packet.
10. Coordinator closes the cycle and starts the next cycle according to the configured interval.

### 5.3 Sequence diagram

```text
Coordinator          Node 01          Node 02          Node 03
     |                  |                |                |
     |---- TOKEN ------>|                |                |
     |                  |                |                |
     |<---- DATA -------|                |                |
     |---- ACK -------->|                |                |
     |                  |                |                |
     |---------------- TOKEN ----------->|                |
     |<---------------- DATA ------------|                |
     |---------------- ACK ------------->|                |
     |                  |                |                |
     |-------------------------------- TOKEN ------------>|
     |<-------------------------------- DATA -------------|
     |-------------------------------- ACK -------------->|
     |                  |                |                |
     |------------- NEXT POLLING CYCLE ------------------|
```

This is conceptual. The coordinator waits for the selected node's packet before granting the next token.

### 5.4 Token ownership

The coordinator should track:
- Current token ID.
- Authorized node ID.
- Polling-cycle ID.
- Token issue time.
- Slot deadline.
- Token status.

Each node should track:
- Its own node ID.
- Last accepted token ID.
- Token-valid flag.
- Token expiry/deadline if provided.
- Current data-packet sequence number.

A node must reject a grant addressed to another node, belonging to a wrong network/session, or older than a grant it has already processed.

## 6. Proposed application packet format

The exact byte-level token format and final sensor packet schema are not established in the available project decisions. The following is a proposed format for implementation.

The RYLR896 provides radio transport and is controlled by the ESP32 over UART using AT commands. The MWMS packet is the application payload carried over that link.

### 6.1 Common header

| Field | Example | Purpose |
|---|---|---|
| `protocol` | `MWMS` | Application identifier |
| `version` | `1` | Packet-format version |
| `message_type` | `TOKEN`, `DATA`, `ACK` | Packet purpose |
| `network_id` | `10` | Logical network |
| `node_id` | `02` | Sender or target node |
| `cycle_id` | `125` | Polling-cycle identifier |
| `token_id` | `501` | Token identifier |
| `sequence` | `88` | Packet sequence |
| `payload` | varies | Message-specific data |
| `checksum` | varies | Optional application-level integrity field |

All values are illustrative, not confirmed deployed values.

### 6.2 Message types

| Message | Direction | Purpose |
|---|---|---|
| `TOKEN` | Coordinator → node | Grants permission to transmit |
| `DATA` | Node → coordinator | Carries sensor readings |
| `ACK` | Coordinator → node | Confirms successful reception and validation |
| `NACK` | Coordinator → node | Reports an invalid/unacceptable packet |
| `STATUS` | Node → coordinator | Optional health/diagnostic message |
| `SYNC` | Coordinator → nodes | Optional session synchronization |
| `JOIN` | Node → coordinator | Optional registration request |

`TOKEN`, `DATA` and `ACK` are sufficient for a basic implementation. Other messages are optional extensions.

## 7. Token grant packet

### 7.1 Purpose

The token grant tells one specific node that it is authorized to transmit.

### 7.2 Proposed fields

| Field | Purpose |
|---|---|
| `message_type` | Must be `TOKEN` |
| `network_id` | Network identifier |
| `destination_node` | Only node authorized by this grant |
| `cycle_id` | Current polling cycle |
| `token_id` | Unique token identifier |
| `slot_duration_ms` | Maximum authorized slot duration |
| `response_timeout_ms` | Maximum wait for node data |
| `max_attempts` | Maximum attempts, if retries are enabled |
| `sampling_reference` | Optional reference to the sample |

The coordinator should not issue a new token until the previous slot is closed, except under a defined recovery procedure.

### 7.3 Illustrative token

```text
MWMS|1|TOKEN|NET=10|DST=02|CYCLE=125|TOKEN=501|SLOT=1500|TIMEOUT=800
```

This human-readable example is proposed. Delimiters, encoding, numeric widths and timing values are not finalized.

### 7.4 Node-side validation

On receiving a token, the node should verify:
1. Protocol identifier is `MWMS`.
2. Packet version is supported.
3. Network ID matches its configuration.
4. Destination matches its own node ID.
5. Token ID has not already been processed.
6. Cycle/token is not stale.
7. The node is not already transmitting under another token.

Only after successful validation should it enter the authorized-transmission state.

## 8. Sensor-data packet

### 8.1 Sensor fields

The MWMS sensor set discussed for each node includes DPS310, BME680 and TLV493D.

| Field | Unit / format | Description |
|---|---|---|
| `dps_temp` | °C | DPS310 temperature |
| `dps_pressure` | hPa or Pa | DPS310 atmospheric pressure |
| `bme_temp` | °C | BME680 temperature |
| `bme_humidity` | %RH | BME680 relative humidity |
| `bme_pressure` | hPa or Pa | BME680 pressure |
| `bme_gas_resistance` | Ω | BME680 gas resistance |
| `tlv_bx` | µT | TLV493D X-axis field |
| `tlv_by` | µT | TLV493D Y-axis field |
| `tlv_bz` | µT | TLV493D Z-axis field |
| `sample_time` | timestamp / uptime | Sample acquisition reference |
| `sensor_status` | bit field | Sensor validity/error flags |

The firmware must use consistent units. Pressure must not alternate between Pa and hPa without an explicit unit indicator or fixed protocol convention.

### 8.2 Illustrative data packet

```text
MWMS|1|DATA|NET=10|NODE=02|CYCLE=125|TOKEN=501|SEQ=88|
DPS_T=29.4|DPS_P=1007.82|
BME_T=29.1|BME_RH=61.2|BME_P=1007.76|BME_GAS=142300|
BX=31.2|BY=-8.4|BZ=42.1|STATUS=OK
```

All readings above are fictional examples, not measured MWMS results.

### 8.3 Invalid or missing sensor readings

Do not silently replace failed readings with zero. Zero may be physically meaningful for some quantities.

**Proposed handling:**
- Include validity flags for each sensor group or field.
- Use a documented invalid marker such as `NA` in text encoding or a reserved value in binary encoding.
- Include sensor-status information for I²C/read errors.
- Distinguish an invalid sensor reading from a lost radio packet.

### 8.4 Payload size and encoding

Measure final payload size against the RYLR896's supported payload limit and selected radio configuration.

Delimited text is easy to inspect during development but consumes more bytes. A compact binary payload may be preferable as node count and sensor fields increase.

Choose the final encoding after measuring:
- Encoded payload length.
- Radio airtime at selected LoRa settings.
- UART transmission time.
- Available token-slot duration.
- Expected number of nodes.

## 9. Acknowledgement and validation

### 9.1 Why ACK is needed

An ACK tells the transmitting node that the coordinator received and accepted its data packet. Without an ACK, a node cannot know whether the data was lost or only the acknowledgement was lost.

### 9.2 Coordinator validation sequence

On receiving a data packet, check:
1. Network identity.
2. Sender matches the currently authorized node.
3. Cycle ID matches the active cycle.
4. Token ID matches the active token.
5. Sequence is valid and not a duplicate.
6. Message type is `DATA`.
7. Required fields are present.
8. Numeric values parse correctly and meet configured plausibility checks.
9. Packet arrived before the slot deadline.

Only accepted packets should be added as valid measurement records.

### 9.3 Proposed ACK fields

| Field | Purpose |
|---|---|
| `message_type` | `ACK` |
| `destination_node` | Node being acknowledged |
| `cycle_id` | Polling cycle |
| `token_id` | Token associated with transmission |
| `sequence` | Sequence being acknowledged |
| `status` | `ACCEPTED` or explicit error |
| `next_node` | Optional next scheduled node |

Illustrative ACK:

```text
MWMS|1|ACK|NET=10|DST=02|CYCLE=125|TOKEN=501|SEQ=88|STATUS=ACCEPTED
```

The coordinator could combine an ACK with the next token grant to reduce control-message overhead. Treat this as a later optimization; first implement and test separate messages.

### 9.4 ACK rules

- A node accepts an ACK only when node, cycle, token and sequence identifiers match its outstanding transmission.
- An old ACK must not complete a current transaction.
- The coordinator acknowledges acceptance only after validation.
- A duplicate packet must not create a second measurement record.

## 10. Timeout, retry and duplicate handling

The coordinator needs a defined response to missing packets so one unavailable node cannot block all others.

### 10.1 Proposed timeout sequence

1. Coordinator sends a token.
2. Coordinator starts a response timer.
3. If valid data arrives before the deadline, validate it.
4. If valid, send ACK and close the slot.
5. If no packet arrives, record a timeout.
6. Optionally reissue the token once.
7. If the retry fails, mark the node missed for that cycle.
8. Proceed to the next node.

### 10.2 Proposed retry policy

A conservative starting policy is one initial data attempt plus one retry after timeout or a retryable failure. After the retry limit, close the slot and continue.

This is a proposed starting policy, not a verified MWMS setting. Actual values should be selected through testing.

### 10.3 Duplicate suppression

A data packet may be received even if its ACK is lost. The node may then retransmit the same packet.

Use a duplicate key such as:

`(network_id, node_id, cycle_id, token_id, sequence)`

If the same key is received again:
- Do not create a second measurement record.
- Re-send ACK if the packet is otherwise valid.
- Log the event as a duplicate/retransmission.

This prevents duplicate measurements in the laptop dataset.

## 11. Timing and slot design

### 11.1 Slot components

A slot may include:
1. Token-grant airtime and delivery allowance.
2. Node processing and radio turnaround.
3. Data-packet airtime and delivery allowance.
4. Coordinator validation.
5. ACK airtime and delivery allowance.
6. Guard time for turnaround and timing uncertainty.

### 11.2 Timing model

Let:
- `Tg` = token-grant airtime/delivery allowance.
- `Tp` = node processing time.
- `Td` = data-packet airtime/delivery allowance.
- `Ta` = acknowledgement airtime/delivery allowance.
- `Tguard` = guard time.
- `N` = number of nodes.

Then:

`Tslot = Tg + Tp + Td + Ta + Tguard`

Approximate cycle duration:

`Tcycle = N × Tslot + Tcycle_overhead`

These are planning equations. Actual values depend on spreading factor, bandwidth, coding rate, preamble, payload length, radio-module behavior and measured delays.

### 11.3 Timing diagram

```text
Time  ───────────────────────────────────────────────────────────────>

Coordinator:
  TOKEN-01       RX DATA-01      ACK-01
  |--------------|---------------|
                                 TOKEN-02      RX DATA-02     ACK-02
                                 |-------------|--------------|
                                                               TOKEN-03 ...

Node 01:
  LISTEN → TOKEN VALID → TRANSMIT DATA → WAIT ACK → LISTEN

Node 02:
  LISTEN ───────────────────────→ TOKEN VALID → TRANSMIT DATA → WAIT ACK

Node 03:
  LISTEN ─────────────────────────────────────────────────────→ TOKEN VALID
```

A node without the token remains in receive/listen mode and does not transmit application data.

### 11.4 Timing values to measure

Measure token airtime, data airtime, ACK airtime, UART response time, radio turnaround, observed packet delay, retry behavior and complete cycle duration. Do not choose timeout values only by guesswork. Use sufficient margin for the actual radio configuration.

## 12. State machines

### 12.1 Sensor-node states

| State | Behavior | Exit condition |
|---|---|---|
| `BOOT` | Initialize MCU/peripherals | Initialization complete |
| `SENSOR_INIT` | Initialize DPS310, BME680, TLV493D | Ready or error recorded |
| `RADIO_INIT` | Configure RYLR896 and address | Radio ready |
| `LISTEN` | Wait for token | Valid token received |
| `TOKEN_VALIDATE` | Check destination/network/cycle/token | Valid or invalid |
| `DATA_PREPARE` | Read/cache sensor values and format packet | Packet ready |
| `TRANSMIT` | Send data through RYLR896 | Attempt complete |
| `WAIT_ACK` | Wait for matching ACK | ACK or timeout |
| `RETRY` | Retransmit if allowed | Retry complete |
| `SLOT_COMPLETE` | Close current token transaction | Return to listen |
| `ERROR_RECOVERY` | Recover radio/sensor state and log error | Recovery complete |

### 12.2 Coordinator states

| State | Behavior | Exit condition |
|---|---|---|
| `INIT` | Initialize radio, node table and schedule | Ready |
| `NODE_SELECT` | Select next registered node | Node selected |
| `TOKEN_SEND` | Issue token grant | Grant sent or error |
| `WAIT_DATA` | Open receive window | Data or timeout |
| `VALIDATE_DATA` | Check source/token/sequence/fields | Accepted/rejected |
| `ACK_SEND` | Send ACK or NACK where applicable | Response sent |
| `RETRY_DECISION` | Decide whether to retry | Retry or skip |
| `NEXT_NODE` | Advance schedule | Next node selected |
| `CYCLE_COMPLETE` | Record cycle summary | Next cycle begins |

### 12.3 Safety rules

- A node must not transmit application data in `LISTEN`.
- A node must not treat an arbitrary radio packet as a token.
- The coordinator must not grant overlapping transmission permissions.
- The previous token must be closed or expired before the next grant.
- Late packets must be checked against the active token and cycle.
- A reset node must return to a safe listening state and wait for a fresh grant.

## 13. RYLR896 and UART implementation

### 13.1 Radio interface

The RYLR896 is controlled by the ESP32 through UART using AT commands. The ESP32 firmware handles configuration, addressed sends, UART response parsing, received-message extraction and error/time-out handling.

The MWMS token protocol is implemented at the application layer. The RYLR896 addressed LoRa link is not itself LoRaWAN.

### 13.2 Firmware-layer separation

```text
Application layer
  ├── Sensor acquisition
  ├── Packet construction / parsing
  ├── Token state machine
  └── Data logging

Radio-control layer
  ├── UART driver
  ├── RYLR896 AT-command interface
  ├── Addressed send
  └── Receive-line parser

Hardware layer
  ├── DPS310 driver
  ├── BME680 driver
  ├── TLV493D driver
  └── ESP32 GPIO / I2C / power management
```

This separation allows the token state machine to be tested without all sensors connected.

### 13.3 UART parser recommendations

- Read complete module response lines.
- Do not assume one UART read equals one complete message.
- Handle partial lines and multiple lines in the receive buffer.
- Apply bounded timeouts to AT-command responses.
- Distinguish module status responses from received application payloads.
- Validate the application payload after extracting it.
- Avoid long blocking waits that prevent protocol and sensor tasks from running.

## 14. Logging and laptop/Python processing

The ESP32-S3 receiver forwards received data over USB serial. The laptop's Python application can parse the packet, validate fields and sequence numbers, associate measurements with node IDs, store data and plot readings.

Preserve communication metadata, not just sensor values.

### 14.1 Recommended log fields

| Field | Purpose |
|---|---|
| `gateway_time` | Reception time |
| `node_id` | Source node |
| `cycle_id` | Polling cycle |
| `token_id` | Associated token |
| `sequence` | Data sequence |
| `packet_status` | Accepted/rejected/duplicate/timeout |
| `RSSI` | Received signal strength, if available |
| `SNR` | Signal-to-noise ratio, if available |
| `retry_count` | Number of attempts |
| `interarrival_ms` | Time between consecutive receptions |
| `payload_length` | Application payload length |
| `sensor_values` | Parsed readings |

Capture RSSI, SNR and timestamps from actual receiver/module output when available. Do not invent values or infer them from radio settings.

### 14.2 Illustrative event log

```text
[10:00:00.000] CYCLE_START cycle=125
[10:00:00.050] TOKEN_SENT node=01 token=501
[10:00:00.420] DATA_RX node=01 token=501 seq=88
[10:00:00.435] DATA_ACCEPTED node=01
[10:00:00.450] ACK_SENT node=01 token=501 seq=88
[10:00:00.600] TOKEN_SENT node=02 token=502
[10:00:01.400] TIMEOUT node=02 token=502
[10:00:01.450] TOKEN_RETRY node=02 token=503
[10:00:01.820] DATA_RX node=02 token=503 seq=91
[10:00:01.840] DATA_ACCEPTED node=02
[10:00:01.900] TOKEN_SENT node=03 token=504
```

All timestamps and IDs are fictional examples.

## 15. Error handling and recovery

| Error | Recommended response |
|---|---|
| Token grant not delivered | Coordinator times out and may retry grant |
| Node does not receive token | Node remains listening |
| Data packet not received | Record timeout and apply retry policy |
| ACK not received | Node may retransmit using same packet identity |
| Duplicate packet | Suppress duplicate record; optionally repeat ACK |
| Wrong node transmits | Reject/log unauthorized packet |
| Stale token received | Node ignores it |
| Wrong cycle ID | Reject or log stale packet |
| Invalid sensor field | Mark field invalid; do not silently use zero |
| UART/radio error | Recover interface and log failure |
| Node reboot | Return to listen and wait for fresh grant |
| Coordinator reboot | Start a new session/epoch before granting tokens |

### 15.1 Coordinator restart protection

A coordinator reboot may make old token information ambiguous. A robust implementation should include a session/epoch identifier that changes when the coordinator starts a new session.

**Proposed extension:** Add `session_id` to token, data and ACK packets. Nodes reject messages from earlier sessions. The method for generating/distributing the session ID remains to be finalized.

## 16. Security and robustness

A token is a coordination mechanism, not cryptographic authentication. A device capable of transmitting a forged packet may imitate a token or data message if the network has no authentication.

For a prototype:
- Validate network ID, sender address, node ID, token ID and cycle ID.
- Reject malformed and oversized payloads.
- Reject stale and duplicate messages.
- Do not accept a packet merely because it contains the word `TOKEN`.
- Maintain a whitelist of registered node addresses.

For a production system, consider message authentication codes, per-node or shared keys, replay protection, secure key storage and authenticated firmware updates. These are future enhancements unless already implemented.

## 17. Scalability and performance

Polling-cycle duration grows as nodes are added. Each node consumes time for token grant, data transmission, acknowledgement and guard time.

Select and test:
- Number of nodes.
- Sensor sampling interval.
- Data payload size.
- LoRa spreading factor, bandwidth and coding rate.
- Token-slot duration.
- Retry limit.
- Polling-cycle interval.

Evaluate node count and reporting interval using the actual radio configuration and payload size. Do not infer maximum network size from nominal radio range alone.

## 18. Testing and validation plan

### Test 1 — Single-node token operation
- Start coordinator and one sensor node.
- Confirm node remains silent before token receipt.
- Send a token grant.
- Confirm node transmits one data packet.
- Confirm coordinator validates and acknowledges it.

**Expected:** Node transmits only after a valid token.

### Test 2 — Multi-node sequential operation
- Configure at least two nodes with unique IDs and addresses.
- Grant token to Node 01 and verify Node 02 remains silent.
- Complete Node 01's slot.
- Grant token to Node 02 and verify it transmits only in its slot.

**Expected:** Nodes transmit in coordinator-defined sequence.

### Test 3 — Missing-node timeout
- Grant a token to a node that is powered off or prevented from responding.
- Verify timeout logging and retry/skip behavior.
- Verify later nodes still receive slots.

**Expected:** One unavailable node does not permanently block the network.

### Test 4 — ACK loss and duplicate suppression
- Allow coordinator to receive a packet.
- Simulate ACK loss.
- Allow node to retransmit.
- Verify no duplicate measurement record is created.

**Expected:** Retransmission does not duplicate data.

### Test 5 — Unauthorized transmission
- Cause a non-authorized node to transmit during another node's slot.
- Verify coordinator rejects or flags it.

**Expected:** Only the currently authorized node is accepted.

### Test 6 — Range and link-quality testing
At each test distance record packets transmitted/received, PDR, mean RSSI, mean SNR, mean interarrival time, retries, node ID and token ID.

### Test 7 — Long-duration operation
Monitor missed tokens, missed packets, duplicates, resets, sequence continuity, battery voltage and total cycle duration.

## 19. Performance metrics

### 19.1 Packet delivery ratio

`PDR (%) = (Number of valid packets received / Number of data packets transmitted) × 100`

Define whether retransmissions count as separate attempts or whether the denominator counts unique scheduled data packets.

### 19.2 Packet loss ratio

`Packet loss (%) = 100 − PDR (%)`

Use the same counting convention as PDR.

### 19.3 Mean RSSI

`Mean RSSI = Sum of received packet RSSI values / Number of received packets`

RSSI is normally expressed in dBm.

### 19.4 Mean SNR

`Mean SNR = Sum of received packet SNR values / Number of received packets`

SNR is normally expressed in dB.

### 19.5 Mean interarrival time

For `n` received packets with arrival times `t1, t2, ..., tn`:

`Mean interarrival = Sum(ti − t(i−1)) / (n − 1)`

Use milliseconds if timestamps are in milliseconds. State whether the calculation is per node or across the complete network.

### 19.6 End-to-end latency

If node sample time and receiver arrival time use synchronized clocks:

`Latency = Receiver arrival time − Sample generation time`

If clocks are not synchronized, use a round-trip or gateway-local timing method and describe it. Do not subtract timestamps from unsynchronized clocks.

### 19.7 Token success rate

`Token success rate (%) = (Number of token slots completed successfully / Number of token slots issued) × 100`

Define successful completion as receipt and acceptance of a valid packet within the allowed slot.

## 20. Recommended implementation phases

| Phase | Work | Completion criterion |
|---|---|---|
| 1 | Single-node radio communication | ESP32 sends and receiver parses packet |
| 2 | Unique node addressing | Multiple nodes are distinguished |
| 3 | Token grant | Only addressed node responds |
| 4 | Sequential polling | Coordinator serves nodes one by one |
| 5 | ACK and timeout | Successful and missed slots handled |
| 6 | Retry and duplicate suppression | Lost ACK does not duplicate data |
| 7 | Sensor integration | All selected sensor values included |
| 8 | Receiver/Python logging | Data and communication metadata recorded |
| 9 | Range/reliability testing | PDR, RSSI, SNR and latency measured |
| 10 | Long-duration testing | Stability and recovery demonstrated |

## 21. Established decisions versus items to finalize

This section is important for research-paper accuracy.

### 21.1 Established project architecture

- MWMS uses sensor nodes and a central gateway/coordinator concept.
- Sensor nodes use ESP32-based controllers and RYLR896 LoRa modules.
- The sensor set includes DPS310, BME680 and TLV493D.
- Nodes have unique IDs/addresses.
- The coordinator grants transmission permission sequentially.
- The authorized node sends its sensor readings.
- The gateway receives and validates packets before moving to the next scheduled node.
- The receiver path includes an ESP32-S3 and USB serial forwarding to a laptop/Python environment.
- The token mechanism is intended to reduce simultaneous node transmissions and collisions among cooperating nodes.

### 21.2 Proposed details in this document

Confirm these in firmware before describing them as implemented:
- Exact token and data packet fields.
- Text-delimited versus binary encoding.
- Token ID and cycle ID format.
- Session/epoch identifier.
- ACK and NACK payload formats.
- Timeout and retry values.
- Duplicate-suppression key.
- Sensor validity bit-field layout.
- Token-slot duration and guard time.
- Whether ACK and next token grant are combined.
- Authentication and encryption.
- Final maximum node count and reporting interval.

### 21.3 Claims requiring experimental evidence

Do not claim these until supported by repeatable tests and logs:
- Zero packet collisions.
- Guaranteed packet delivery.
- Fully reliable token handover.
- A specific maximum number of nodes.
- A specific end-to-end latency.
- A specific packet delivery ratio.
- A specific maximum range under all conditions.
- Successful recovery from every node/gateway failure.

## 22. Conclusion

The MWMS token-based communication architecture uses a central coordinator to control access to the shared LoRa channel. Each sensor node waits for a token grant, transmits its sensor data only when authorized, and then waits for acknowledgement or slot completion. The coordinator validates the received packet, records sensor and communication metadata, and schedules the next node.

This approach provides an organized method for multi-node data collection and is intended to reduce simultaneous transmissions among cooperating MWMS nodes. Reliability depends on correct token validation, unique addressing, packet sequencing, timeout handling, duplicate suppression and robust coordinator scheduling.

The next implementation priority is to finalize the application packet format and demonstrate the complete token → data → acknowledgement → next-token sequence with multiple physical nodes. Timing, reliability and scalability claims should be treated as measured results only after those tests.

---

## Appendix A — Compact example of one polling cycle

The following is illustrative only:

```text
Coordinator starts cycle 125

1. Coordinator → Node 01
   TOKEN: cycle=125, token=501, destination=01

2. Node 01 → Coordinator
   DATA: cycle=125, token=501, sequence=88, sensor readings

3. Coordinator → Node 01
   ACK: cycle=125, token=501, sequence=88, status=ACCEPTED

4. Coordinator → Node 02
   TOKEN: cycle=125, token=502, destination=02

5. Node 02 → Coordinator
   DATA: cycle=125, token=502, sequence=91, sensor readings

6. Coordinator → Node 02
   ACK: cycle=125, token=502, sequence=91, status=ACCEPTED

7. Coordinator → Node 03
   TOKEN: cycle=125, token=503, destination=03

8. Node 03 does not respond before timeout

9. Coordinator records NODE_TIMEOUT for Node 03
   Coordinator applies configured retry/skip policy

10. Coordinator closes cycle 125
    Coordinator begins the next polling cycle
```

## Appendix B — Minimum packet identity rule

Preserve these identifiers in every sensor-data packet:

- `network_id`
- `node_id`
- `cycle_id`
- `token_id`
- `sequence`

Together, these fields associate a packet with its source and authorized communication opportunity, detect stale packets and suppress duplicates.

## Appendix C — Documentation note

This document describes the MWMS architecture and a proposed implementation-level protocol. It does not claim that every proposed field, retry mechanism, timing value or security feature is already present in current firmware. Update the status labels after each implementation and validation milestone.
