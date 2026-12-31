#include <cstdint>
#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>

#include "pl011_poll_in.h"

// common_stubs.h (included via pl011_poll_in.h) already provides:
//   struct device, struct uart_config, struct k_spinlock,
//   struct pl011_data, struct pl011_regs, get_uart(), BIT(),
//   and declares: extern volatile void *mock_regs_ptr;
// We must NOT redefine any of those. mock_regs_ptr is defined in the target .c.

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // Owned, zero-initialised register block and driver data.
    static struct pl011_regs regs;
    static struct pl011_data dev_data;
    static struct device dev;

    std::memset(&regs, 0, sizeof(regs));
    std::memset(&dev_data, 0, sizeof(dev_data));
    std::memset(&dev, 0, sizeof(dev));

    FuzzedDataProvider fdp(data, size);

    // Fill the register block from fuzzer input so the target sees varied
    // hardware state (FR, CR, DR, IMSC, MIS, etc.).
    regs.dr    = fdp.ConsumeIntegral<uint32_t>();
    regs.rsr   = fdp.ConsumeIntegral<uint32_t>();
    regs.fr    = fdp.ConsumeIntegral<uint32_t>();
    regs.ilpr  = fdp.ConsumeIntegral<uint32_t>();
    regs.ibrd  = fdp.ConsumeIntegral<uint32_t>();
    regs.fbrd  = fdp.ConsumeIntegral<uint32_t>();
    regs.lcr_h = fdp.ConsumeIntegral<uint32_t>();
    regs.cr    = fdp.ConsumeIntegral<uint32_t>();
    regs.ifls  = fdp.ConsumeIntegral<uint32_t>();
    regs.imsc  = fdp.ConsumeIntegral<uint32_t>();
    regs.ris   = fdp.ConsumeIntegral<uint32_t>();
    regs.mis   = fdp.ConsumeIntegral<uint32_t>();
    regs.icr   = fdp.ConsumeIntegral<uint32_t>();
    regs.dmacr = fdp.ConsumeIntegral<uint32_t>();

    // Bias the register state toward a "ready to receive" configuration so
    // the poll loop can make forward progress instead of always early-exiting.
    // RXFE (0x10) clear => data available; RXE|UARTEN set => enabled.
    if (fdp.ConsumeBool()) {
        regs.fr &= ~PL011_FR_RXFE;
    } else {
        regs.fr |= PL011_FR_RXFE;
    }
    if (fdp.ConsumeBool()) {
        regs.cr |= (PL011_CR_RXE | PL011_CR_UARTEN);
    }

    // Populate driver data fields that the target may consult.
    dev_data.sbsa           = fdp.ConsumeBool();
    dev_data.clk_freq       = fdp.ConsumeIntegral<uint32_t>();
    dev_data.sw_call_txdrdy = fdp.ConsumeBool();
    dev_data.irq_cb         = nullptr;
    dev_data.irq_cb_data    = nullptr;

    // Wire up the device: .data -> our pl011_data, .config unused (NULL).
    dev.data   = &dev_data;
    dev.config = nullptr;

    // Point the MMIO accessor at our register block before every call.
    mock_regs_ptr = &regs;

    // Output character buffer for the target to write into.
    unsigned char c = 0;

    // Invoke the target under test.
    (void)pl011_poll_in(&dev, &c);

    // Reset the global pointer so no stale state leaks between iterations.
    mock_regs_ptr = nullptr;

    return 0;
}