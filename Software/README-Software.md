>[!warning]
>DELETE TEXT AFTER CREATING REPO. 


>[!attention]
>This is the general README file in case there is any software or code in this project. 

Use cases for this file could include, but are not limited to:
- Instructions for flashing or setting up a coding environment
- Short description of what the code is supposed to do *(the code itself should be written in a way that is some what easy to understand)*
- Block diagrams explaining more complex parts
- **Limit the use of spaces for file names**

## Building

From the repository root, configure and build both applications with:

```sh
cmake -S Software -B build
cmake --build build --parallel
```

This creates one executable:

- `build/PRJK3` runs the HTTP backend and Raspberry Pi UART controller together.

## UART compatibility and acknowledgements

The existing frame format and additive checksum remain unchanged so older firmware can still parse frames. Updated peers additionally protect control-command envelopes and junction/RFID responses with CRC-16/CCITT-FALSE.

Updated Pi control commands include a 16-bit command ID and CRC16 in the payload. The ATmega replies with `SYS_SYSTEM/SUB_ACK`; HTTP returns `202 Accepted` when a command was sent but no acknowledgement arrived. Commands are not automatically retransmitted, avoiding duplicate actuator actions. Older ATmega firmware ignores the extra control payload and executes the command, but cannot acknowledge it.

RFID requests use a 16-bit request ID, UID, and CRC16, with the ID echoed in a matching CRC-protected response. If the Pi replies using the legacy one-byte response, the ATmega retries using the original UID-only payload. Junction responses are likewise CRC16-protected by updated Pi firmware while the ATmega continues to accept legacy responses.