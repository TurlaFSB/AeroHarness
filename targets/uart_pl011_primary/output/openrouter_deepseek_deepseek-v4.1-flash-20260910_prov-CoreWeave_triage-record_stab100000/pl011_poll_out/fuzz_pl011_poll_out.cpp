#include <cstdint>
#include <cstddef>
#include <cstring>

#include "pl011_poll_out.h"

#ifndef PL011_FR_TXFF
#define PL011_FR_TXFF 0x20
#endif

/* ------------------------------------------------------------------ */
/* Mock hardware backing store.                                        */
/* ------------------------------------------------------------------ */
static struct pl011_regs g_mock_regs;

static inline bool addr_in_mock(uintptr_t addr)
{
    uintptr_t base = reinterpret_cast<uintptr_t>(&g_mock_regs);
    uintptr_t end  = base + sizeof(g_mock_regs);
    return addr >= base && addr < end;
}

extern "C" uint32_t sys_read32(uintptr_t addr)
{
    if (addr_in_mock(addr)) {
        const volatile uint32_t *p =
            reinterpret_cast<const volatile uint32_t *>(addr);
        return *p;
    }
    return 0u;
}

extern "C" void sys_write32(uint32_t value, uintptr_t addr)
{
    if (addr_in_mock(addr)) {
        volatile uint32_t *p = reinterpret_cast<volatile uint32_t *>(addr);
        *p = value;
    }
}

extern "C" uint32_t readl(uintptr_t addr)
{
    return sys_read32(addr);
}

extern "C" void writel(uint32_t value, uintptr_t addr)
{
    sys_write32(value, addr);
}

/* ------------------------------------------------------------------ */
/* Mock device instance.                                               */
/* ------------------------------------------------------------------ */
static struct pl011_data g_pl011_data;
static struct device g_pl011_dev;

/* ------------------------------------------------------------------ */
/* Harness entry point.                                                */
/* ------------------------------------------------------------------ */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size == 0) {
        return 0;
    }

    const size_t max_bytes = 4096;
    if (size > max_bytes) {
        size = max_bytes;
    }

    std::memset(&g_mock_regs, 0, sizeof(g_mock_regs));
    std::memset(&g_pl011_data, 0, sizeof(g_pl011_data));
    std::memset(&g_pl011_dev, 0, sizeof(g_pl011_dev));

    /* UART ready to transmit: TX FIFO not full, UART enabled. */
    g_mock_regs.fr = 0;
    g_mock_regs.cr = 0x301;

    /* Wire up the device. Point the config at the mock register block
     * so that the driver's MMIO accesses land inside g_mock_regs. */
    g_pl011_dev.config = reinterpret_cast<const void *>(&g_mock_regs);
    g_pl011_dev.data = &g_pl011_data;

    /* Initialize driver data. */
    g_pl011_data.sbsa = false;
    g_pl011_data.clk_freq = 48000000u;
    g_pl011_data.sw_call_txdrdy = false;
    g_pl011_data.irq_cb = nullptr;
    g_pl011_data.irq_cb_data = nullptr;
    g_pl011_data.uart_cfg.baudrate = 115200u;
    g_pl011_data.uart_cfg.parity = 0;
    g_pl011_data.uart_cfg.stop_bits = 1;
    g_pl011_data.uart_cfg.data_bits = 8;
    g_pl011_data.uart_cfg.flow_ctrl = 0;

    for (size_t i = 0; i < size; ++i) {
        /* Keep TX FIFO not full so poll_out never spins forever. */
        g_mock_regs.fr &= ~PL011_FR_TXFF;

        pl011_poll_out(&g_pl011_dev, data[i]);
    }

    return 0;
}