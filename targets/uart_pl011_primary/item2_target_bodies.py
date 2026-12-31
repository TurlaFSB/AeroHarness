"""
Target definitions for Work Plan item 2 (Dimension B self-repair statistical rigor).

Each entry's `body` is copied VERBATIM from zephyr-src/drivers/serial/uart_pl011.c
(confirmed line-for-line against that file during preparation, Oct 2 2026), with only
the `static` storage-class keyword stripped from the one function actually being
fuzzed in each target (so it gets external linkage and can be called from a
separately-compiled harness.cpp) -- any OTHER function it calls that isn't itself a
chosen target is embedded as a `static` helper in the same translation unit, kept
exactly as the real driver wrote it. No target function's logic is rewritten,
simplified, or reinterpreted; this is a copy-and-relink operation, not a
reimplementation. `helpers` lists those embedded dependency functions in the order
they must appear (callees before callers). `macros` lists the exact real PL011_*
bit-flag values (from uart_pl011_registers.h, independently re-read during
preparation) this target's body plus its helpers actually reference, pre-resolved
from BIT(n) to a hex literal -- fed to the LLM as ExtractedHeaderContext.magic_constants
so the prompt is not context-free (see FAILURE_TAXONOMY.md's entry on why the generic
CASTExtractor can't discover these on its own for real driver-style code).
"""
from dataclasses import dataclass, field
from typing import Dict, List


@dataclass
class ItemTwoTarget:
    name: str
    signature: str  # one-line real declaration, semicolon-terminated, for the .h forward decl
    body: str        # real body of `name` itself (NOT including helpers), static keyword stripped
    helpers: List[str] = field(default_factory=list)  # real bodies of embedded static dependencies, in order
    macros: Dict[str, str] = field(default_factory=dict)  # name -> resolved hex value
    ccn: int = 0


TARGETS: List[ItemTwoTarget] = [
    ItemTwoTarget(name='pl011_poll_in', signature='int pl011_poll_in(const struct device *dev, unsigned char *c);', body='int pl011_poll_in(const struct device *dev, unsigned char *c)\n{\n\tvolatile struct pl011_regs *uart = get_uart(dev);\n\n\tif (!pl011_is_readable(dev)) {\n\t\treturn -1;\n\t}\n\n\t/* got a character */\n\t*c = (unsigned char)uart->dr;\n\n\treturn 0;\n}', helpers=['static bool pl011_is_readable(const struct device *dev)\n{\n\tstruct pl011_data *data = (struct pl011_data *)dev->data;\n\tvolatile struct pl011_regs *uart = get_uart(dev);\n\tuint32_t cr = uart->cr;\n\n\tif (!data->sbsa &&\n\t    (!(cr & PL011_CR_UARTEN) || !(cr & PL011_CR_RXE))) {\n\t\treturn false;\n\t}\n\n\treturn (uart->fr & PL011_FR_RXFE) == 0U;\n}'], macros={'PL011_CR_RXE': '0x200', 'PL011_CR_UARTEN': '0x1', 'PL011_FR_RXFE': '0x10'}, ccn=3),
    ItemTwoTarget(name='pl011_poll_out', signature='void pl011_poll_out(const struct device *dev, unsigned char c);', body='void pl011_poll_out(const struct device *dev,\n\t\t\t\t\t     unsigned char c)\n{\n\tvolatile struct pl011_regs *uart = get_uart(dev);\n\n\t/* Wait for space in FIFO */\n\twhile (uart->fr & PL011_FR_TXFF) {\n\t\t; /* Wait */\n\t}\n\n\t/* Send a character */\n\tuart->dr = (uint32_t)c;\n}', helpers=[], macros={'PL011_FR_TXFF': '0x20'}, ccn=2),
    ItemTwoTarget(name='pl011_isr', signature='void pl011_isr(const struct device *dev);', body="void pl011_isr(const struct device *dev)\n{\n\tstruct pl011_data *data = (struct pl011_data *)dev->data;\n\tvolatile struct pl011_regs *uart = get_uart(dev);\n\n\t/* Clear CTS modem status interrupt and disable it */\n\tif (uart->mis & PL011_IMSC_CTSMIM) {\n\t\tuart->icr = PL011_IMSC_CTSMIM;\n\t\tuart->imsc &= ~PL011_IMSC_CTSMIM;\n\t}\n\n\t/* Clear error interrupts (OE, BE, PE, FE) so they don't\n\t * re-fire endlessly.  The error status is still available\n\t * via uart_err_check() which reads RSR.\n\t */\n\tif (uart->mis & PL011_IMSC_ERROR_MASK) {\n\t\tuart->icr = uart->mis & PL011_IMSC_ERROR_MASK;\n\t}\n\n\t/* Verify if the callback has been registered */\n\tif (data->irq_cb) {\n\t\tK_SPINLOCK(&data->irq_cb_lock) {\n\t\t\tdata->irq_cb(dev, data->irq_cb_data);\n\t\t}\n\t}\n}", helpers=[], macros={'PL011_IMSC_CTSMIM': '0x2', 'PL011_IMSC_ERROR_MASK': '0x780'}, ccn=4),
]
