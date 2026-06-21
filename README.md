# STM32 ⇄ BeagleBone Green UART Conversation Logger

A simple two-way text "chat" between an STM32 microcontroller and a BeagleBone Green (BBG), connected over UART. Each side has its own terminal — type a message on either device, press Enter, and it's sent to the other side. The BBG additionally logs every message from both sides, with timestamps, to `conversation_log.txt`.

## How it works

- **STM32** talks to its own PC terminal over **USART3** (via ST-Link's virtual COM port), and talks to the BBG over **UART5**.
- **BeagleBone Green** talks to its own SSH terminal via **stdin/stdout**, and talks to the STM32 over **UART4** (`/dev/ttyS4`).
- Typing a line and pressing Enter on either device sends that line to the other device, which prints it locally prefixed with `[STM32]:` or `[BBG]:`.
- The BBG logs every message (both directions) to `conversation_log.txt`, with a timestamp and sender label, and writes a separator line at the start of each new run.
- Both sides continuously exchange a PING/PONG heartbeat to detect and report a lost or restored connection (see Connection monitoring below).
- The BBG exits cleanly on Ctrl+C or `systemctl stop` (SIGTERM), logging a closing line before shutting down.

```
STM32 (USART3) <--- PC terminal ---> You
   |
   | UART5 <-----------------> UART4
   |
BeagleBone Green (stdin/stdout) <--- SSH terminal ---> You
   |
   v
conversation_log.txt
```

## Repository structure (branches)

This repo is organized into branches rather than folders:

- `main` — this README only
- `stm32` — STM32CubeIDE firmware project
- `bbg` — BeagleBone Green C program

Check out the relevant branch to get the code for that device:
```
git checkout stm32
git checkout bbg
```

## Hardware setup

- STM32 UART5 ⇄ BBG UART4, wired RX↔TX, TX↔RX, plus a common ground.
- On the STM32, UART5 is broken out on connector **CN_8**, using **PD_2 (RX)** and **PC_12 (TX)**.
- On the BBG, UART4 uses pins **P9.11 (RX)** and **P9.13 (TX)**, enabled via a device tree overlay (`BB-UART4-00A0.dtbo`) — see Software Setup below.
- Both sides' baud rates must match (default used here: **115200**, 8 data bits, no parity, 1 stop bit).

## Software setup

### STM32
1. Open the project in STM32CubeIDE.
2. Confirm USART3 and UART5 are both configured at 115200 baud, with global interrupts enabled for each in NVIC settings.
3. Build and flash.

### BeagleBone Green
1. Enable the UART4 overlay — edit `/boot/uEnv.txt` and add:
   ```
   uboot_overlay_addr4=/lib/firmware/BB-UART4-00A0.dtbo
   ```
2. Reboot, then confirm `/dev/ttyS4` exists.
3. Build the program:
   ```
   gcc uart_conv.c -o uart_conv
   ```
4. Run it:
   ```
   sudo ./uart_conv
   ```

## Usage

- On the STM32's PC terminal: type a message, press Enter (Backspace works to edit before sending) — it's sent to the BBG and shown there as `[STM32]: ...`.
- On the BBG's SSH terminal: type a message, press Enter — it's sent to the STM32 and shown there as `[BBG]: ...`.
- Every message from both sides is appended to `conversation_log.txt` on the BBG, e.g.:
  ```
  ---------------------------------
  new run, new conversation
  [2026-06-21 13:02:11] STM32: hello from the chip
  [2026-06-21 13:02:18] BBG: hello back
  ```

## Connection monitoring (heartbeat)

Both sides continuously check that the connection is actually alive, rather than just assuming it:

- The BBG sends a `PING` to the STM32 every 5 seconds.
- The STM32 replies with `PONG` immediately upon receiving a `PING`.
- If the BBG doesn't see a `PONG` for **10 seconds**, it prints and logs a "lost connection" warning — and a "connection restored" message once pongs resume.
- The STM32 mirrors this in reverse: if it stops receiving `PING`s for **10 seconds**, it prints its own "lost connection to BBG" warning, and reports when pings resume.

`PING`/`PONG` traffic is invisible in both the live terminal output and the log file — only the lost/restored transitions are shown.

## Known limitations

- VS Code's Remote-SSH extension dropped support for 32-bit ARM hosts (like the BBG) starting with version 1.123 — use VS Code 1.122 or earlier for remote editing on the board.
- The log file grows indefinitely; there's no rotation or size limit.
- A lost connection is detected and reported by both sides (via the heartbeat), but there's no automatic recovery of anything sent during the outage — communication just resumes normally once a real connection returns.

## Possible improvements

- Log rotation or a maximum file size.
- Live timestamp display in the terminal output, not just in the log file.
- Configurable ping interval/timeout instead of hardcoded constants.
