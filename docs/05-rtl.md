# Phase 6 — turn the specification into a circuit

The RTL core is independent from the C implementation. It consists of
configuration/status flip-flops, input and output memories (260 bytes each),
a 24-bit CRC datapath, 7-bit whitening datapath, an FSM, and a level IRQ.
All logic is synchronous to clk except combinational read muxes and IRQ output.

```mermaid
flowchart LR
 CPU[CPU MMIO] --> Reg[Register decode]
 Reg --> In[Input byte RAM]
 Reg --> FSM[Control FSM]
 In --> CRC[24-bit CRC]
 In --> W[7-bit whitening]
 CRC --> W
 W --> Out[Output byte RAM]
 Out --> CPU
 FSM --> IRQ[Pending AND Enable]
 IRQ --> GIC[Interrupt controller]
```

TX uses input as CRC data and passes it through the whitener. Then CRC is
serialized and whitened with the continuing LFSR. RX first dewhitens each byte,
feeds the plain PDU to CRC, and compares the three dewhitened trailer bytes.
On mismatch hardware prevents output reads even though intermediate output RAM
contains plain bytes. At most 257 payload cycles + 3 trailer cycles + a few
control cycles. With a 100 MHz clock this is about 2.6 microseconds (theoretical
core time, not measured end-to-end). No clock domain crossing in this version.
Byte arrays and four-byte CPU write access may map to registers/distributed
RAM, not block RAM; a production version would redesign memory banking.

Read the combinational functions crc_byte and whiten_byte: synthesis unrolls
eight bit steps into XOR gates, not eight software iterations at runtime.
Nonblocking assignments update flops at the clock edge, RHS uses old values.
VALIDATE rejects invalid settings before indexing RAM. PAYLOAD finishes by
entering TRAILER on index == pdu_len. TRAILER compares the final byte including
the mismatch in that same cycle (nonblocking assignment pitfall).
RESET aborts and masks; pending is set last to win same-cycle W1C.

```sh
make rtl-vectors # generate bench even without a simulator
make test-rtl    # requires Icarus Verilog (iverilog and vvp)
```
Bench independently derives expected outputs from the Python bit-level oracle;
checks every output word, CRC, error/status, IRQ gating/ack, reset and writes
while BUSY, 728 transactions. Add a VCD dump, look in GTKWave at index/CRC/
whitener, and deliberately change a tap to localize first divergent byte.
No claim of synthesis, timing closure, or RTL simulation until those tools run.
