#include <cstdint>
#include <cstring>
#include <cstdlib>

#include "pl011_isr.h"

#include <fuzzer/FuzzedDataProvider.h>

/* ------------------------------------------------------------------ */
/* Mock hardware backing store                                        */
/* ------------------------------------------------------------------ */

/*
 * Backing register block. If the header declares get_uart() as an
 * extern function (or references an extern register block), the linker
 * resolves it here.
 */
struct pl011_regs g_pl011_regs;

/*
 * If the header does NOT provide get_uart(), we supply one. The macro
 * PL011_ISR_HAS_GET_UART is expected to be defined by the header when
 * it already provides the accessor.
 */
#ifndef PL011_ISR_HAS_GET_UART
extern "C" struct pl011_regs *get_uart(void)
{
    return &g_pl011_regs;
}
#endif

/* ------------------------------------------------------------------ */
/* Fuzzer entry point                                                 */
/* ------------------------------------------------------------------ */

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (data == nullptr) {
        return 0;
    }

    FuzzedDataProvider fdp(data, size);

    /* Zero the register block so every run starts from a clean state. */
    std::memset(&g_pl011_regs, 0, sizeof(g_pl011_regs));

    /*
     * Populate the register block from fuzzer input.
     */
    g_pl011_regs.dr    = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.rsr   = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.fr    = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.ilpr  = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.ibrd  = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.fbrd  = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.lcr_h = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.cr    = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.ifls  = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.imsc  = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.ris   = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.mis   = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.icr   = fdp.ConsumeIntegral<uint32_t>();
    g_pl011_regs.dmacr = fdp.ConsumeIntegral<uint32_t>();

    /*
     * Bias the flag register toward "TX FIFO ready" so the ISR's
     * transmit path is reachable and does not spin waiting for
     * hardware that never becomes ready.
     */
    g_pl011_regs.fr |= 0xFFu;

    /*
     * Ensure the raw interrupt status has at least one bit set so the
     * ISR does not early-return on an empty status.
     */
    if (g_pl011_regs.ris == 0) {
        g_pl011_regs.ris = fdp.ConsumeIntegral<uint32_t>();
        if (g_pl011_regs.ris == 0) {
            g_pl011_regs.ris = 0x1u;
        }
    }
    if (g_pl011_regs.mis == 0) {
        g_pl011_regs.mis = g_pl011_regs.ris;
    }

    /* ------------------------------------------------------------------ */
    /* Build the device and its private data                              */
    /* ------------------------------------------------------------------ */

    struct device dev;
    std::memset(&dev, 0, sizeof(dev));

    struct pl011_data pdata;
    std::memset(&pdata, 0, sizeof(pdata));

    /*
     * Initialize the private data with fuzzer-controlled values.
     * clk_freq is used for baud-rate computations; keep it non-zero to
     * avoid divide-by-zero in the driver.
     */
    pdata.clk_freq = fdp.ConsumeIntegralInRange<uint32_t>(1u, 0xFFFFFFFFu);
    pdata.sbsa     = fdp.ConsumeBool();
    pdata.sw_call_txdrdy = false;

    /*
     * Optionally install a callback. The callback is a plain function
     * pointer; we provide a no-op so the ISR can invoke it without
     * crashing.
     */
    static uint8_t cb_sink[64];
    std::memset(cb_sink, 0, sizeof(cb_sink));

    pdata.irq_cb = [](const struct device *d, void *user_data) {
        (void)d;
        (void)user_data;
    };
    pdata.irq_cb_data = cb_sink;

    /*
     * Point the device at the private data. This is the critical
     * wiring: if the ISR dereferences dev->data without it being set,
     * we get a NULL+offset SEGV.
     */
    dev.data = &pdata;

#ifdef PL011_DEVICE_HAS_DRIVER_DATA
    dev.driver_data = &pdata;
#endif

    /*
     * The ISR may dereference dev->config (e.g. to obtain the register
     * base or a name). Leaving it NULL causes a NULL+offset SEGV at
     * address 0x40. Provide a valid, zero-initialized config struct so
     * any config access resolves to a real object.
     */
    static struct pl011_config cfg;
    std::memset(&cfg, 0, sizeof(cfg));
    cfg.uart = &g_pl011_regs;
    dev.config = &cfg;

    /* ------------------------------------------------------------------ */
    /* Invoke the target ISR                                              */
    /* ------------------------------------------------------------------ */

    pl011_isr(&dev);

    /*
     * A second invocation with the same state exercises re-entrancy and
     * any state the ISR may have latched (e.g. sw_call_txdrdy).
     */
    pl011_isr(&dev);

    return 0;
}