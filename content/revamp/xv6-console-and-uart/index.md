---
title: "Device Drivers I: the UART and the Console"
slug: "xv6-console-and-uart"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 talks to its serial console: the 16550 UART's registers, uartinit(), the sleeping output path through uartwrite() and the spinning one through uartputc_sync() that printk() and panic() use, the interrupt handler, the line editor in consoleintr(), consoleread(), and the split into a top half and a bottom half."
tags: [xv6, risc-v, uart, console, device-driver, interrupts, sleep-wakeup, kernel]
series: "xv6"
series_order: 29
teaches: [xv6-uart-16550-registers, xv6-uartinit, xv6-uartwrite-tx-lock, xv6-uartputc-sync, xv6-uartintr, xv6-consoleintr-editing, xv6-consoleread, xv6-top-bottom-halves, xv6-printk-and-panic]
mentions: [device-interface-registers, polling, io-ports-registers, memory-mapped-vs-port-mapped-io]
prerequisites: [xv6-file-descriptors, io-hardware-interrupts-and-dma, riscv-plic]
merged_from: []
---

Everything you type into xv6 and everything it prints passes through one small device, a UART, and about 500 lines of C in three files. `kernel/uart.c` drives the chip. `kernel/console.c` turns the stream of bytes into lines that a program can `read()`, with backspace and a few control keys. `kernel/printk.c` lets the kernel itself print, even while it is crashing. The driver is the first one in this part of the series, and it shows in a small space the pattern that every driver follows: one half of the code runs for a process and may sleep, the other half runs in the interrupt handler and must not.

The hardware ideas belong to other chapters. A UART is the [serial interface](/serial-interfaces-and-usb#serial-interface) of the computer-organization series, which sends each byte in the [start-stop format](/serial-interfaces-and-usb#start-stop). A driver talks to a device through its [status, control and data registers](/io-hardware-interrupts-and-dma#registers), and learns that the device is ready either by [polling](/io-hardware-interrupts-and-dma#polling) or from an [interrupt](/io-hardware-interrupts-and-dma#interrupts); the operating systems series covers both, together with [buffering](/the-kernel-io-subsystem#buffering). This chapter reads what xv6 does with them, and the UART driver uses both ways of waiting.

**Prerequisites:** [devintr()](/xv6-device-interrupts-and-kerneltrap#devintr) and the [PLIC's claim and complete](/riscv-plic#claim-complete), which deliver the UART's interrupt; [sleep_prepare(), sleep() and wakeup()](/xv6-sleep-and-wakeup#sleep-prepare); [sleep-locks](/xv6-sleeplocks-and-lock-ordering); and [devsw](/xv6-file-descriptors#devices), which routes `read()` and `write()` on the console file to this driver.

## The 16550 UART and its registers {#registers}

QEMU's virt machine has a UART compatible with the National Semiconductor 16550, the chip behind the serial ports of PCs for decades. Its registers are bytes in physical memory starting at `UART0`, which is 0x10000000, so the kernel reaches them with ordinary loads and stores. That is [memory-mapped I/O](/memory-and-io-around-the-processor#mmio-vs-pmio). On a PC the same chip sits at I/O port 0x3F8 and is reached with the special `in` and `out` instructions; RISC-V has no such instructions, so every device register is an address. The kernel page table maps the UART's page at the same address, so these physical addresses work after paging is on. `uart.c` begins with three macros and the register names:

```c id="regs-up"
#define Reg(reg) ((volatile unsigned char *)(UART0 + (reg)))

#define ReadReg(reg)     (*(Reg(reg)))
#define WriteReg(reg, v) (*(Reg(reg)) = (v))

// the UART control registers.
// some have different meanings for read vs write.
// see http://byterunner.com/16550.html
#define RHR             0        // receive holding register (for input bytes)
#define THR             0        // transmit holding register (for output bytes)
#define IER             1        // interrupt enable register
#define IER_RX_ENABLE   (1 << 0) // receiver interrupts
#define IER_TX_ENABLE   (1 << 1) // transmit interrupts
#define FCR             2        // FIFO control register
#define FCR_FIFO_ENABLE (1 << 0)
#define FCR_FIFO_CLEAR  (3 << 1) // clear the content of the two FIFOs
#define ISR             2        // interrupt status register
#define LCR             3        // line control register
#define LCR_EIGHT_BITS  (3 << 0)
#define LCR_BAUD_LATCH  (1 << 7) // special mode to set baud rate
#define LSR             5        // line status register
#define LSR_RX_READY    (1 << 0) // input is waiting to be read from RHR
#define LSR_TX_IDLE     (1 << 5) // THR can accept another character to send
```

From [kernel/uart.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L17-L39).

`volatile` is essential. Each access to a device register has an effect the compiler cannot see: reading the receive register removes a byte from the chip, and writing the transmit register sends one. Without `volatile` the compiler could merge two reads of the status register into one, or drop a store it considers dead, and a polling loop would spin forever on a stale value.

Two offsets have two meanings. Offset 0 is the **receive holding register** (RHR) when read and the **transmit holding register** (THR) when written; offset 2 is the **interrupt status register** (ISR) when read and the **FIFO control register** (FCR) when written. Figure 1 shows the map. The registers xv6 uses are:

- **THR and RHR** carry the data, one byte per access.
- **IER** chooses which events raise the interrupt line: bit 0 for "a byte has arrived", bit 1 for "the transmitter can take more".
- **FCR** turns on the chip's two 16-byte FIFOs, one for each direction, and empties them.
- **LCR** sets the frame format. Its bit 7, the divisor latch access bit, temporarily turns offsets 0 and 1 into the two bytes of the baud-rate divisor.
- **LSR** reports status. Bit 0 (`LSR_RX_READY`) says that a received byte is waiting in RHR. Bit 5 (`LSR_TX_IDLE`) says that the transmitter can accept another byte; with the FIFOs on, it means the transmit FIFO is empty.
- **ISR** names the reason for the current interrupt. xv6 reads it only for its side effect, which [uartintr()](#uartintr) explains.

Offsets 4, 6 and 7 hold the modem control register, the modem status register and a scratch byte. xv6 never touches them.

![A column of eight byte-wide registers starting at address 0x10000000, offsets 0 to 7, with a read column and a write column. Offset 0: read RHR, write THR; with DLAB = 1 it is the divisor's low byte. Offset 1: IER, interrupt enable, bit 0 receive and bit 1 transmit; with DLAB = 1 the divisor's high byte. Offset 2: read ISR, write FCR. Offset 3: LCR, with bit 7 DLAB and bits 0 and 1 the word length. Offset 4: MCR, unused by xv6. Offset 5: LSR, bit 0 RX ready and bit 5 TX idle. Offsets 6 and 7: MSR and scratch, unused by xv6. A callout shows the LSR byte with its eight bits numbered, bits 0 and 5 highlighted.](figures/uart-registers.svg)

*Figure 1. The 16550's registers as xv6 sees them. Offsets 0 and 2 mean different registers for reads and writes, and offsets 0 and 1 change meaning while DLAB is set.*

<Quiz id="q1" />

## uartinit() {#uartinit}

`main()` calls `consoleinit()` first thing on hart 0, before even the boot banner, and `consoleinit()` calls `uartinit()`. It programs the chip in seven writes, here without the blank lines:

```c id="uartinit-up"
void
uartinit(void)
{
  // disable interrupts.
  WriteReg(IER, 0x00);
  // special mode to set baud rate.
  WriteReg(LCR, LCR_BAUD_LATCH);
  // LSB for baud rate of 38.4K.
  WriteReg(0, 0x03);
  // MSB for baud rate of 38.4K.
  WriteReg(1, 0x00);
  // leave set-baud mode,
  // and set word length to 8 bits, no parity.
  WriteReg(LCR, LCR_EIGHT_BITS);
  // reset and enable FIFOs.
  WriteReg(FCR, FCR_FIFO_ENABLE | FCR_FIFO_CLEAR);
  // enable transmit and receive interrupts.
  WriteReg(IER, IER_TX_ENABLE | IER_RX_ENABLE);
  initsleeplock(&tx_lock, "uart");
}
```

Full function: [`uartinit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L48-L74).

1. **IER = 0.** The chip raises no interrupts while it is being configured.
2. **LCR = `0x80`.** Setting the divisor latch bit makes offsets 0 and 1 the divisor.
3. **Divisor = 3.** The low byte goes to offset 0 and the high byte, 0, to offset 1. A 16550 samples each bit 16 times, [as receivers do](/serial-interfaces-and-usb#sampling), so its bit rate is the input clock divided by 16 times the divisor. The classic PC serial crystal runs at 1.8432 MHz, and the comment's 38.4K follows from it:

   $$
   \text{baud} = \frac{1\,843\,200}{16 \times 3} = 38\,400.
   $$

4. **LCR = 3.** Bits 0 and 1 set to 1 select 8 data bits; bit 2 clear means one stop bit and bit 3 clear means no parity. The frame is 8N1, 10 bits on the line per byte. Bit 7 is now 0, so offsets 0 and 1 are THR/RHR and IER again.
5. **FCR = 7.** Bit 0 enables the FIFOs and bits 1 and 2 empty them. Bits 6 and 7 stay 0, which sets the receive trigger level to 1 byte, so every received byte raises an interrupt at once.
6. **IER = 3.** Both interrupts are on from now on.

The order matters in two places. The divisor writes must come between the two LCR writes, because outside that window offset 1 is IER. And interrupts are enabled last, after the FIFOs are cleared, so that a byte left over in the chip cannot interrupt a half-configured driver. Nothing is delivered yet anyway: `plicinit()` and `plicinithart()` run later in `main()`, and the hart's own interrupts stay off until the scheduler turns them on.

The divisor matters for a real wire, where both ends must agree on it. QEMU's emulated UART hands every byte to the host terminal as soon as THR is written, so under QEMU the console runs as fast as the host accepts output, whatever the divisor says.

**Problem.** With the same 1.8432 MHz clock, which divisor gives 9600 baud, and how many bytes per second can an 8N1 line at 38,400 baud carry?

> [!SOLUTION] Show solution
>
> 1. Solve the baud formula for the divisor:
>
>    $$
>    \begin{aligned}
>    \text{divisor} &= \frac{1\,843\,200}{16 \times 9600}\\
>    &= \frac{1\,843\,200}{153\,600} = 12.
>    \end{aligned}
>    $$
>
> 2. An 8N1 frame is 1 start bit, 8 data bits and 1 stop bit, 10 bits per byte. At 38,400 bits per second that is $38\,400 / 10 = 3840$ bytes per second, one byte every $1/3840\ \text{s} \approx 260.4\ \mu\text{s}$.
>
> 3. The 1.8432 MHz crystal is common because it divides evenly into all the standard rates: 115,200 baud uses divisor 1.

<Quiz id="q2" />

## Two ways to send a byte {#output-paths}

Bytes reach THR along two paths, drawn in Figure 2, and the difference between them is the main design decision of the driver.

- **`uartwrite()`** serves `write()` system calls on the console. When the UART is busy, it puts the calling process to sleep until the UART's interrupt says there is room, so the CPU can run other processes in the meantime.
- **`uartputc_sync()`** serves the kernel's own output, `printk()`, and the echo of typed characters. It never sleeps. It spins on the status register with interrupts off until the UART can take the byte.

A `write(1, "hi\n", 3)` from a user program goes through `sys_write()` and `filewrite()` to `devsw[CONSOLE].write`, which `consoleinit()` set to `consolewrite()`. The [file-descriptor chapter](/xv6-file-descriptors#devices) followed that chain. `consolewrite()` is the console's half of it:

```c id="consolewrite-up"
int
consolewrite(int user_src, uint64 src, int n)
{
  char buf[32]; // move batches from user space to uart.
  int i = 0;

  while (i < n) {
    int nn = sizeof(buf);
    if (nn > n - i)
      nn = n - i;
    if (either_copyin(buf, user_src, src + i, nn) == -1)
      break;
    uartwrite(buf, nn);
    i += nn;
  }

  return i;
}
```

Full function: [`consolewrite()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L62-L79).

It copies the user's bytes into a 32-byte buffer on the kernel stack with `either_copyin()`, which uses `copyin()` for a user address, and hands each batch to `uartwrite()`. A 70-byte write therefore becomes three calls, with 32, 32 and 6 bytes. If a copy fails, for example because the user passed a bad pointer, the loop stops and `write()` returns the number of bytes already sent.

![Two paths into the THR register at the bottom. Left path, for user output: write() in user mode, sys_write, filewrite, devsw[1].write which is consolewrite, copy 32 bytes at a time, then uartwrite, which takes the sleep-lock tx_lock, calls sleep_prepare(&tx_chan), checks LSR bit 5 and either writes THR or sleeps; a dashed arrow from uartintr labelled wakeup(&tx_chan) returns to the sleeping writer. Right path, for kernel output and echo: printk and consoleintr's echo call consputc, which calls uartputc_sync; it turns interrupts off with push_off, spins until LSR bit 5 is 1, writes THR and turns interrupts back on with pop_off.](figures/output-paths.svg)

*Figure 2. The two output paths. The left one may sleep and is used only by processes; the right one spins and can be used anywhere.*

## uartwrite(): a sleep-lock and a wait channel {#uartwrite}

```c id="uartwrite-up"
void
uartwrite(char buf[], int n)
{
  acquiresleep(&tx_lock);

  int i = 0;
  while (i < n) {
    sleep_prepare(&tx_chan);
    if (ReadReg(LSR) & LSR_TX_IDLE) {
      WriteReg(THR, buf[i]);
      i += 1;
    } else {
      sleep();
    }
  }

  releasesleep(&tx_lock);
}
```

Full function: [`uartwrite()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L79-L96).

**The sleep-lock `tx_lock`** lets one process at a time send a batch. Without it, two processes writing at once could each find the UART idle and fill it with alternating bytes. It has to be a sleep-lock, because its holder sleeps while it waits for the UART, and xv6 forbids sleeping while holding a spinlock: a spinlock [keeps interrupts off](/xv6-spinlocks#why-interrupts-off) on its hart, and [`sched()`](/xv6-scheduler-and-swtch#sched) panics if the process switching away holds any lock other than its own `p->lock`. A sleep-lock is held across sleeps, and a second writer that finds it taken sleeps too, instead of spinning, as the chapter on [sleep-locks](/xv6-sleeplocks-and-lock-ordering#spin-vs-sleep) explains.

The lock covers one call of `uartwrite()`, which is one batch of at most 32 bytes. Two processes that write long strings at the same moment can still interleave at batch boundaries. xv6's user-level `printf()` goes further: it calls `write()` once per character, so the output of two programs printing at once mixes character by character.

**The wait channel `&tx_chan`** is where a writer sleeps when the UART is busy. The loop registers on the channel with `sleep_prepare()` first, then reads LSR, and only then decides. The condition here is a hardware bit, so there is no condition lock to hold. If the UART's interrupt arrives between the LSR read and `sleep()`, its `wakeup(&tx_chan)` clears the process's channel, and `sleep()` returns at once. The [sleep and wakeup chapter](/xv6-sleep-and-wakeup#kernel-channels) proves that no wakeup is lost this way. After a successful write, the channel stays registered until the next `sleep_prepare()` overwrites it, which is harmless because only `sleep()` acts on it.

The loop checks the status register before every byte, so it never overfills the chip. On a real 38,400-baud line each byte takes about 260 µs to leave, and a long write sleeps once per byte. Under QEMU, which sends each byte immediately, the transmitter is usually idle again by the time the loop looks, and the writer seldom has to sleep; the [lab](#lab) counts how often it does.

> [!DEEPER] Going deeper
> **An older design.** xv6 at commit 5474d4b protected the same loop with a spinlock `tx_lock` and a flag `tx_busy`. The writer slept with `sleep(&tx_chan, &tx_lock)` while `tx_busy` was set, and `uartintr()` took the spinlock, cleared the flag and called `wakeup()`. The current code drops the flag and asks the hardware directly, and the sleep-lock replaces the spinlock because `sleep_prepare()` no longer needs a condition lock passed in. Still earlier versions kept a small ring buffer, `uart_tx_buf`, that the interrupt handler drained.
>
> **Two writers without a common lock.** `uartputc_sync()` does not take `tx_lock`, so an echo or a kernel message on one hart can write THR between another hart's LSR test in `uartwrite()` and its write. Bit 5 means that the whole 16-byte transmit FIFO is empty, so both bytes fit and none is lost; the console only shows them in an unplanned order.
>
> **Why the THR-empty interrupt keeps coming.** With `IER_TX_ENABLE` set, the 16550 raises an interrupt each time its transmit side becomes empty. Reading ISR or writing THR clears that interrupt, which is why `uartintr()` reads ISR even though it ignores the value.

<Quiz id="q3" />

## uartputc_sync() and printk() {#uartputc-sync}

```c id="uartputc-up"
void
uartputc_sync(int c)
{
  if (panicking == 0)
    push_off();

  if (panicked) {
    for (;;)
      ;
  }

  // wait for UART to set Transmit Holding Empty in LSR.
  while ((ReadReg(LSR) & LSR_TX_IDLE) == 0)
    ;
  WriteReg(THR, c);

  if (panicking == 0)
    pop_off();
}
```

Full function: [`uartputc_sync()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L102-L120).

The core is three lines: spin until LSR bit 5 is set, then write THR. [`push_off()` and `pop_off()`](/xv6-spinlocks#push-off) around it turn interrupts off on this hart and restore them afterwards, so that no interrupt handler on the same hart runs between the check and the write.

`printk()` uses this path, through `consputc()`, for a set of reasons that make a classic interview question:

- **No process may exist.** `main()` prints the boot banner before the process table is even initialised. `sleep()` needs a current process, and there is none.
- **The caller may hold spinlocks.** Kernel code prints while holding locks, for example `procdump()`, which `consoleintr()` calls while it holds `cons.lock`. Sleeping with a spinlock held is forbidden.
- **The caller may be an interrupt handler.** It runs on top of whatever was interrupted, possibly the scheduler with no process at all, and it must not sleep.
- **The kernel may be dying.** `panic()` must be able to print when locks, the scheduler or interrupts are what went wrong.

Spinning wastes the CPU while the UART is busy, but kernel messages are rare and short. `printk()` takes a spinlock `pr.lock` around a whole call, so the output of two calls on different harts does not mix; the tour of [console output from three harts](https://xv6.jyotiprakash.org/tours/38-console-output-from-three-harts.html) follows three harts printing at the same time. [Its code](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/printk.c#L62-L135) formats `%d`, `%x`, `%p`, `%s` and a few more, and sends every character through `consputc()`.

The two flags at the top of `uartputc_sync()` come from `panic()`:

```c id="panic-up"
void
panic(char *s)
{
  panicking = 1;
  printk("panic: ");
  printk("%s\n", s);
  panicked = 1; // freeze uart output from other CPUs
  for (;;)
    ;
}
```

Full function: [`panic()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/printk.c#L137-L146).

While `panicking` is 1, `printk()` skips `pr.lock` and `uartputc_sync()` skips `push_off()` and `pop_off()`. A panic can come from inside that machinery, for example `pop_off()` panics when it finds interrupts on, and a panic that called it again would never finish its message. Once the message is out, `panicked` is set, and any hart that later calls `uartputc_sync()` spins forever inside it. The panic message stays the last kernel line on the console instead of scrolling away under other harts' output.

<Quiz id="q4" />

## uartintr(): one handler for both directions {#uartintr}

When you press a key, the terminal sends its byte to the UART. The chip stores it in the receive FIFO, sets LSR bit 0 and raises its interrupt line, which is PLIC source 10. A hart with interrupts on traps, `devintr()` claims source 10 from the PLIC, and calls `uartintr()`:

```c id="uartintr-up"
void
uartintr(void)
{
  ReadReg(ISR); // acknowledge the interrupt

  if (ReadReg(LSR) & LSR_TX_IDLE) {
    // UART finished transmitting; wake up sending thread.
    wakeup(&tx_chan);
  }

  // read and process incoming characters, if any.
  while (1) {
    int c = uartgetc();
    if (c == -1)
      break;
    consoleintr(c);
  }
}
```

Full function: [`uartintr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L138-L155).

The UART has one interrupt line for both directions. ISR could tell the handler which event raised it, but xv6 ignores the value and simply checks both directions every time.

1. **Acknowledge.** Reading ISR clears a pending "transmitter empty" interrupt inside the chip.
2. **Output.** If the transmitter is idle, a writer sleeping in `uartwrite()` may continue, so the handler calls `wakeup(&tx_chan)`. When no one is waiting, the wakeup finds no process on that channel and does nothing.
3. **Input.** [`uartgetc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L124-L133) returns the byte in RHR if LSR bit 0 says one is waiting, and -1 otherwise. The loop drains the whole receive FIFO and passes every byte to `consoleintr()`.

Draining matters. The receive interrupt stays asserted as long as data waits in the FIFO, so a handler that took one byte and returned would be interrupted again at once. If several bytes arrived together, for example a pasted line, one interrupt handles all of them. After `uartintr()` returns, `devintr()` completes source 10 at the PLIC, and the UART can interrupt again.

Every hart enables source 10 in `plicinithart()`, so on a machine with several harts, any hart that has interrupts on may take the UART's interrupt. The PLIC hands the source to the first hart that claims it; a second hart that trapped for the same interrupt claims 0, and `devintr()` then does nothing. The [PLIC chapter](/riscv-plic#harts) of the RISC-V course explains why the claim is atomic.

Everything this handler calls must be safe in an interrupt. `wakeup()` only takes process locks and changes states, and `consoleintr()` takes the spinlock `cons.lock`. Nothing sleeps, because the handler may be running on the [scheduler's stack](/xv6-device-interrupts-and-kerneltrap#scheduler-window) with no process, or on top of a process that holds locks.

![The input path from left to right in two rows. Top row: a key press, the byte entering the UART's receive FIFO with LSR bit 0 set, the interrupt line into PLIC source 10, the hart trapping into usertrap or kerneltrap, devintr calling plic_claim which returns 10, uartintr, uartgetc reading RHR, consoleintr. From consoleintr one branch goes down to consputc and uartputc_sync, the echo back to the terminal, and another stores the byte in cons.buf at index e. Bottom row: on a newline, consoleintr sets w = e and calls wakeup(&cons.r); the shell, asleep in consoleread on channel &cons.r, becomes runnable, copies the line to user memory and read() returns.](figures/input-path.svg)

*Figure 3. One keystroke from the wire to `read()`. The echo is sent from the interrupt handler; the reader runs only when a whole line is ready.*

The [tour of one keystroke](https://xv6.jyotiprakash.org/tours/37-a-keystrokes-journey.html) on xv6, line by line follows the same path one source line at a time.

## consoleintr(): editing the line {#consoleintr}

A program that calls `read()` on the console should get a finished line, after the user has corrected typing mistakes. The console therefore keeps typed characters in its own buffer and edits them there before any reader sees them. The buffer and its three indices are one structure:

```c id="cons-up"
struct {
  struct spinlock lock;

  // input circular buffer
#define INPUT_BUF_SIZE 128
  char buf[INPUT_BUF_SIZE];
  uint r; // Read index
  uint w; // Write index
  uint e; // Edit index
} cons;
```

From [kernel/console.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L47-L56).

The indices only grow, and a byte lives at `buf[i % 128]`. They split the buffer into three parts, as Figure 4 shows:

- from `r` to `w`: finished lines that no reader has taken yet;
- from `w` to `e`: the line being typed, which the user may still edit;
- the rest: free space.

Always $r \le w \le e$ and $e - r \le 128$. The edit index `e` is what makes line editing possible: a backspace moves `e` back, but it can never move below `w`, so a line that has been finished and handed to readers cannot be changed. The indices are 32-bit `uint`, and when one wraps around from $2^{32} - 1$ to 0 the arithmetic still works, because 128 divides $2^{32}$ and differences such as $e - r$ are computed modulo $2^{32}$.

`consoleintr()` runs once per received byte, holding `cons.lock`. The control keys come first:

```c id="consoleintr-a-up"
void
consoleintr(int c)
{
  acquire(&cons.lock);

  switch (c) {
  case C('P'): // Print process list.
    procdump();
    break;
  case C('U'): // Kill line.
    while (cons.e != cons.w &&
           cons.buf[(cons.e - 1) % INPUT_BUF_SIZE] != '\n') {
      cons.e--;
      consputc(BACKSPACE);
    }
    break;
  case C('H'): // Backspace
  case '\x7f': // Delete key
    if (cons.e != cons.w) {
      cons.e--;
      consputc(BACKSPACE);
    }
    break;
```

From [kernel/console.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L146-L168).

The macro `C(x)` is `x - '@'`, the ASCII code of Control-x. `'@'` is 64, so `C('P')` is $80 - 64 = 16$, `C('U')` is 21, `C('H')` is 8, the backspace character, and `C('D')` is 4. Most terminals send 127, DEL, for the Backspace key, so both codes erase.

- **Ctrl-P** prints the process table with [procdump()](/xv6-workbench#procdump). The character is not stored.
- **Ctrl-U** erases the whole line being typed: it moves `e` back to `w` one character at a time. The second test, for a newline at `e - 1`, never decides anything, because a newline always sets `w`, so the first test stops the loop first.
- **Backspace and DEL** erase one character, if there is one after `w`.

Erasing must also clear the character from the screen. [`consputc(BACKSPACE)`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L34-L45) sends three bytes: backspace moves the terminal's cursor left, a space overwrites the character, and a second backspace moves the cursor back onto the blank. `BACKSPACE` is the value 0x100, which no byte can have, so it never collides with a real character. Every other byte takes the default branch:

```c id="consoleintr-b-up"
  default:
    if (c != 0 && cons.e - cons.r < INPUT_BUF_SIZE) {
      c = (c == '\r') ? '\n' : c;

      // echo back to the user.
      consputc(c);

      // store for consumption by consoleread().
      cons.buf[cons.e++ % INPUT_BUF_SIZE] = c;

      if (c == '\n' || c == C('D') || cons.e - cons.r == INPUT_BUF_SIZE) {
        // wake up consoleread() if a whole line (or end-of-file)
        // has arrived.
        cons.w = cons.e;
        wakeup(&cons.r);
      }
    }
    break;
  }

  release(&cons.lock);
}
```

From [kernel/console.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L169-L190); the whole function is [`consoleintr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L146-L190).

A byte is accepted only if it is not 0 and the buffer has room. The Return key sends a carriage return, 13, which is stored as a newline, 10, the line end programs expect. The kernel echoes the byte, because the terminal shows only what the machine sends back, then stores it at `e`. Three events finish the line by setting `w = e` and waking the readers on `&cons.r`: a newline, a Ctrl-D, or a full buffer. A full buffer has to count, because otherwise a 129th byte without a newline could never be stored, and no reader would ever be woken to make room.

Take a buffer with $r = w = e = 0$ and type `a`, `b`, `c`, DEL, `d`, Return. Figure 4 follows the indices:

1. `a`, `b` and `c` are echoed and stored at 0, 1 and 2, so $e = 3$.
2. DEL finds $e \ne w$, moves `e` to 2 and echoes the erase sequence. The `c` stays in `buf[2]` but is now free space.
3. `d` is stored at 2, over the `c`, and $e = 3$.
4. Return is stored as a newline at 3, so $e = 4$. The line is finished, `w` becomes 4, and a reader wakes up and finds the 4 bytes `abd\n` between `r` and `w`.

![Four snapshots of the first eight slots of cons.buf, indices 0 to 7, with arrows for r, w and e below. After typing abc: slots 0 to 2 hold a, b, c; r = w = 0 and e = 3. After DEL: e = 2, slot 2 still holds c but is shaded as free. After d: slot 2 holds d and e = 3. After Return: slot 3 holds a newline, w = e = 4, and the region from r to w, abd and newline, is marked ready for read. A legend explains: r to w finished lines, w to e the line being edited, from e on free space.](figures/cons-buffer.svg)

*Figure 4. The console buffer while a line is typed and corrected. A backspace moves only `e`; the line becomes readable when Return moves `w`.*

**Problem.** The buffer has $r = w = e = 126$. You type `x`, `y`, `z` and Return. At which array positions do the four bytes land, and what are `r`, `w` and `e` afterwards?

> [!SOLUTION] Show solution
>
> 1. Each byte goes to `buf[e % 128]`, then `e` grows by one. The positions are $126 \bmod 128 = 126$, $127 \bmod 128 = 127$, $128 \bmod 128 = 0$ and $129 \bmod 128 = 1$.
> 2. After Return, $e = 130$ and the newline sets $w = 130$. No one has read yet, so $r = 126$.
> 3. A reader now finds $w - r = 4$ bytes and reads them from positions 126, 127, 0 and 1, in order. The indices never wrap back to small values; only the array positions do.

<Quiz id="q5" />

## consoleread(): waiting for a whole line {#consoleread}

`read()` on the console arrives through `devsw[CONSOLE].read` in `consoleread()`. The first half waits until a finished line exists:

```c id="consoleread-a-up"
int
consoleread(int user_dst, uint64 dst, int n)
{
  uint target;
  int c;
  char cbuf;

  target = n;
  acquire(&cons.lock);
  while (n > 0) {
    // wait until interrupt handler has put some
    // input into cons.buffer.
    while (cons.r == cons.w) {
      if (killed(myproc())) {
        release(&cons.lock);
        return -1;
      }
      sleep_prepare(&cons.r);
      release(&cons.lock);
      sleep();
      acquire(&cons.lock);
    }
```

From [kernel/console.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L87-L108).

The loop waits on $r = w$, "no finished input", and not on $r = e$. Characters between `w` and `e` are still being edited, and a reader that took them could not be told about a later backspace. This is the usual sleep loop of the [sleep and wakeup chapter](/xv6-sleep-and-wakeup#sleep-prepare): register on `&cons.r` while holding `cons.lock`, release the lock, sleep, take the lock again and test once more. `consoleintr()` changes `w` only under the same lock, so the wakeup cannot slip in between the test and the registration. A process that has been killed returns -1 instead of waiting for input that may never come.

The second half copies bytes, one at a time:

```c id="consoleread-b-up"
    c = cons.buf[cons.r++ % INPUT_BUF_SIZE];
    if (c == C('D')) { // end-of-file
      if (n < target) {
        // Save ^D for next time, to make sure
        // caller gets a 0-byte result.
        cons.r--;
      }
      break;
    }
    // copy the input byte to the user-space buffer.
    cbuf = c;
    if (either_copyout(user_dst, dst, &cbuf, 1) == -1)
      break;
    dst++;
    --n;
    if (c == '\n') {
      // a whole line has arrived, return to
      // the user-level read().
      break;
    }
  }
  release(&cons.lock);
  return target - n;
}
```

From [kernel/console.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L110-L138), without blank lines; the whole function is [`consoleread()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L87-L138).

`either_copyout()` copies to a user address with `copyout()`, or to a kernel address directly, depending on `user_dst`. The read stops at the first of three events:

- **A newline** is copied and ends the read. One `read()` returns at most one line, even if more are waiting.
- **The count runs out.** A `read(0, buf, 2)` with `abd\n` waiting returns 2 bytes, `ab`. The next `read()` finds `d\n` already finished and returns 2 more without sleeping.
- **A Ctrl-D** ends the read without being copied. If it is the first byte, the read returns 0, which programs take as end of file. If bytes came before it, as in `hi` followed by Ctrl-D, the read returns 2, and `cons.r--` leaves the Ctrl-D in the buffer, so the next `read()` returns 0. A single Ctrl-D after some text therefore does two things: the current `read()` returns the text, and the next `read()` returns 0, so the program sees end of file without a second Ctrl-D. A Unix terminal differs here: there, Ctrl-D after text only sends the text, and a second Ctrl-D is needed for end of file.

Typing ahead works the same way. If you type a command while another is still running, no one is reading. The characters are echoed and stored at once, from the interrupt handler, and the finished lines wait between `r` and `w` until the shell reads them. Only when 128 bytes are waiting does the console drop what you type, and it drops it silently, without an echo.

> [!REALRUN] On a real machine
> Upstream xv6 at the series' commit, booted with one hart. At the prompt we type `cat` and Return, then `abc`, DEL, `d`, Return, then `wrong`, Ctrl-U, `ok`, Return, and finally Ctrl-D. The terminal shows:
>
> ```text id="linedit-screen"
> $ cat
> abd
> abd
> ok
> ok
> $
> ```
>
> Each line appears twice: first the echo from `consoleintr()` while we type, then `cat`'s own output when its `read()` returns the finished line. The bytes the kernel actually sent are these, with `^H` for the backspace byte and `^D` for the echoed Ctrl-D:
>
> ```text id="linedit-bytes"
> $ cat
> abc^H ^Hd
> abd
> wrong^H ^H^H ^H^H ^H^H ^H^H ^Hok
> ok
> ^D$
> ```
>
> DEL produced one erase sequence and Ctrl-U five, one per letter of `wrong`. `cat` never saw the `c` or the `wrong`. The Ctrl-D was the first byte of a new read, so `read()` returned 0, `cat` exited and the shell printed its prompt.

<Quiz id="q6" />

<Quiz id="q7" />

## Top half and bottom half {#halves}

The driver's functions fall into two groups, according to who runs them.

- The **top half** runs in a process, during a system call: `consolewrite()`, `uartwrite()` and `consoleread()`. It may sleep, because there is a process to put to sleep, and it does sleep, for a free UART or for a finished line.
- The **bottom half** runs in the interrupt handler: `uartintr()` and `consoleintr()`. It must never sleep and should finish quickly. It moves bytes between the device and a buffer, and wakes the top half.

The two halves meet only at shared state, each piece with its own rule:

- **`cons.buf` and `r`, `w`, `e`**: `consoleread()` takes finished lines and `consoleintr()` stores and edits them, both under the spinlock `cons.lock`.
- **The channel `&cons.r`**: `consoleread()` sleeps on it and `consoleintr()` wakes it; `cons.lock` keeps the test and the registration together.
- **The channel `&tx_chan`**: `uartwrite()` sleeps on it and `uartintr()` wakes it; registering before the LSR test means no wakeup is lost.
- **The UART registers**: `uartwrite()` writes THR and `uartintr()` reads ISR, LSR and RHR; `tx_lock` keeps writers apart.

`uartputc_sync()` and `printk()` belong to neither half; they run from either, which is exactly why they spin. Figure 5 draws the split.

`cons.lock` must be a spinlock because the bottom half takes it, and an interrupt handler cannot sleep waiting for a sleep-lock. `acquire()` turns interrupts off on its hart, and that also prevents a deadlock. If `consoleread()` held `cons.lock` with interrupts on and a keystroke interrupt arrived on the same hart, the handler's `acquire()` would find the lock held by its own hart. xv6's `acquire()` checks for this and panics with "acquire"; a spinlock without that check would spin forever. With interrupts off the keystroke waits, in the UART and the PLIC, until `release()` turns them on again; it may also be taken at once by another hart, which spins briefly until the reader releases the lock.

Keeping the bottom half small matters more as devices get faster. While a handler runs, the interrupted code waits, and on this hart further interrupts wait too. The UART handler does a few register reads, at most one line of editing and a wakeup; the reader's real work, copying into user memory and everything the program does next, happens later in the top half when the scheduler runs it.

On xv6, line by line, the concept page on [console input](xv6:concept/console-input) gathers the input side, and [consoleintr()](xv6:kernel/console.c#consoleintr) and [consoleread()](xv6:kernel/console.c#consoleread) are annotated with every name linked.

![Two horizontal bands separated by a dashed line labelled interrupt boundary. Upper band, the top half, running in a process and allowed to sleep: consoleread, consolewrite and uartwrite. Lower band, the bottom half, running in the interrupt handler and never sleeping: uartintr and consoleintr. Between them, the shared state: cons.buf with r, w and e under the spinlock cons.lock, and the channel tx_chan. Arrows: consolewrite calls uartwrite; uartintr calls consoleintr; dashed wakeup arrows go up from consoleintr to consoleread on &cons.r and from uartintr to uartwrite on &tx_chan. To the side, a box usable from both halves: printk and consputc, calling uartputc_sync, which spins.](figures/halves.svg)

*Figure 5. The top half sleeps and the bottom half wakes it. The only connections are the shared buffer, two wait channels and the device's registers.*

> [!DEEPER] Going deeper
> **Larger kernels.** Linux splits the bottom half further. The hard interrupt handler only acknowledges the device and queues work; softirqs, tasklets, workqueues and threaded interrupt handlers do the rest later, the last two in a kernel thread that may sleep. Its serial drivers pass received bytes to a tty layer, whose line discipline does the editing that `consoleintr()` does here, with signals such as Ctrl-C added.
>
> **What `panicked` does not stop.** `uartwrite()` does not test `panicked`, so after a panic on one hart, a process running on another hart can still print through `write()` for a while. Only kernel output is frozen.

<Quiz id="q8" />

## Lab: does uartwrite() ever sleep? {#lab}

The lab runs on your own checkout of upstream xv6 at the series' commit. It counts how often `uartwrite()` finds the UART busy, how many UART interrupts arrive and how many bytes come in, while `cat` prints a whole file.

**Read.** `uartwrite()` and `uartintr()` above, which xv6, line by line annotates as [uartwrite()](xv6:kernel/uart.c#uartwrite) and [uartintr()](xv6:kernel/uart.c#uartintr), and `procdump()` in `kernel/proc.c`, which Ctrl-P calls.

**Change.** Add three counters to `kernel/uart.c`:

```diff id="lab-diff-uart"
--- a/kernel/uart.c
+++ b/kernel/uart.c
@@ -43,2 +43,3 @@
 static int tx_chan; // &tx_chan is the "wait channel"
+uint64 uartstat[3]; // sleeps in uartwrite, interrupts, bytes received
 
@@ -90,2 +91,3 @@
     } else {
+      __atomic_fetch_add(&uartstat[0], 1, __ATOMIC_RELAXED);
       sleep();
@@ -141,2 +143,3 @@
   ReadReg(ISR); // acknowledge the interrupt
+  __atomic_fetch_add(&uartstat[1], 1, __ATOMIC_RELAXED);
 
@@ -152,2 +155,3 @@
       break;
+    __atomic_fetch_add(&uartstat[2], 1, __ATOMIC_RELAXED);
     consoleintr(c);
```

and print them at the top of `procdump()`:

```diff id="lab-diff-proc"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -689,6 +689,8 @@
   struct proc *p;
   char *state;
+  extern uint64 uartstat[3];
 
-  printk("\n");
+  printk("\nuart: %ld sleeps, %ld interrupts, %ld bytes in\n",
+         uartstat[0], uartstat[1], uartstat[2]);
   for (p = proc; p < &proc[NPROC]; p++) {
     if (p->state == UNUSED)
```

**Run.** Boot with `make qemu CPUS=1`, type `cat README`, and press Ctrl-P when the prompt is back.

**Observe.** Predict the three numbers before you look. `README` holds 2,441 bytes. `cat` reads it in pieces of at most 512 bytes and writes each piece, which makes 5 `write()` calls, and `consolewrite()` cuts each piece into batches of 32 bytes, so `uartwrite()` runs 77 times and puts 2,441 bytes into THR one by one. On the input side, the terminal sends the 10 characters of `cat README`, the Return and the Ctrl-P.

> [!REALRUN] On a real machine
> After the text of `README` and the next prompt, Ctrl-P printed:
>
> ```text id="lab-out"
> uart: 0 sleeps, 2476 interrupts, 12 bytes in
> 1 sleep  init
> 2 run    sh
> ```
>
> `uartwrite()` never found the UART busy, so it never slept, although it sent all 2,441 bytes of the file. QEMU passes a byte to the host the moment THR is written and sets LSR bit 5 again at once, so by the time the loop reads LSR for the next byte, the transmitter is idle. The interrupt count changes a little from run to run, but it is always close to the number of bytes sent: almost every byte written to THR is followed by a transmitter-empty interrupt, whose `wakeup(&tx_chan)` finds nobody waiting. The 12 bytes that came in account for at most 12 of them. On this machine nearly every UART interrupt announces output that no process waited for. The shell shows as `run` because the Ctrl-P arrived just after it printed its prompt and before it was back asleep in `consoleread()`; a slower key press finds it as `sleep`.

**Check.** On a real 16550 at 38,400 baud, about how many times would `uartwrite()` sleep while `cat README` runs, and how long would the file take to leave the machine?

> [!SOLUTION] Show solution
>
> 1. LSR bit 5 means that the transmit FIFO is empty. The loop writes a byte only then, so it never has more than one byte waiting behind the one being shifted out.
> 2. The first byte moves from the FIFO into the shift register at once, so bit 5 is set again and the second byte is written without a wait. From then on the FIFO holds the next byte for the whole 260.4 µs that the previous byte needs on the wire, the loop finds bit 5 clear, and the writer sleeps until the interrupt. That is about one sleep per byte, roughly 2,400 sleeps for the 2,441 bytes.
> 3. At 3840 bytes per second the file needs $2441 / 3840 \approx 0.64$ s. The CPU is free during almost all of that time, which is what the sleeping path buys over spinning.
> 4. The loop never fills the 16-byte FIFO. A driver that wrote up to 16 bytes whenever bit 5 was set would sleep about 16 times less often.

The [next chapter](/xv6-virtio-queues) moves to the other device on the board, the virtio disk, where the [same two halves](/xv6-disk-request-end-to-end#overview) exchange whole blocks instead of single bytes, and the device reads and writes memory by itself.
