# BLE packet engine IP laboratory

Original educational digital accelerator + Linux platform driver, not a commercial
Si-Vision block or a claim of an unimplemented industry standard. The design
implements a narrow Bluetooth LE bit-processing primitive: CRC-24 and channel
whitening (encode and decode). It does not transmit RF, implement HCI, validate
PDU structure, or replace BlueZ.

Learn by replaying each phase using Git; see [study roadmap](docs/00-roadmap.md).
The project's contract is its own register map and ABI, not a vendor datasheet.
