LoRa packet-count-driven test firmware update

Files:
- LoRa_Test_Sender_ESP32_DevModule_Full.ino: sender (ESP32 Dev Module, address 1)
- LoRa_Test_Receiver_ESP32_DevModule.ino: receiver (ESP32 Dev Module, address 2)

Upload the sender sketch to the sensor node and the receiver sketch to the ground-station node. Keep both RYLR896 radios on the same BAND/PARAMETER and network ID 10. UART pins are GPIO16 (ESP32 RX <- radio TX) and GPIO17 (ESP32 TX -> radio RX), baud 115200.

On the receiver Serial Monitor, enter distance_m,packet_count, e.g. 10,100. The sender now stops after the requested number of module-accepted DATA sends rather than after 60 seconds. The receiver ends the run when it receives DONE and has a 45-minute safety timeout.

PDR definition in run_summary:
PDR (%) = 100 * rx_unique / tx_attempts.
- tx_attempts: every DATA send command attempted by the sender, with unique sequence IDs.
- tx_accepted: commands for which the RYLR896 returned +OK.
- tx_errors: commands that did not receive a successful AT acknowledgement.
- rx_unique: unique DATA sequence IDs received by the receiver.
- missing_packets = max(tx_attempts - rx_unique, 0).

The denominator is tx_attempts because an AT acknowledgement timeout does not prove that the radio failed to transmit. tx_accepted and tx_errors are also reported so the distinction is visible.

Timing logs:
Sender emits one JSON tx_timing record per DATA attempt with tx_start_ms, tx_end_ms, send_transaction_ms, since_previous_tx_start_ms, sequence, and counters. Receiver packet records include rx_ms (millis uptime), rx_elapsed_ms (elapsed since test start), and interarrival_ms. The run summary reports mean/min/max receiver inter-arrival time and total run duration.

Note: firmware has not been compiled or hardware-tested in this environment. Please upload both sketches together because the DONE message format changed to include tx_attempts.
