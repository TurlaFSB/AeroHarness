#include <cstdint>
#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>

#include "pl011_isr.h"

// common_stubs.h (included via pl011_isr.h) already provides:
//   struct device, struct uart_config, struct k_spinlock,
//   struct pl011_data, struct pl011_regs, get_uart(dev), BIT()
//   extern volatile void *mock_regs_ptr;  (defined in target .c)
//
// We must NOT redefine any of those. We only provide the harness.

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // Owned register block, pointed to by mock_regs_ptr before each call.
    static struct pl011_regs regs;

    // Owned device data (zero-initialised).
    static struct pl011_data dev_data;

    // Owned device struct.
    static struct device dev;

    // Reset register block and device data to a clean state.
    std::memset(&regs, 0, sizeof(regs));
    std::memset(&dev_data, 0, sizeof(dev_data));
    std::memset(&dev, 0, sizeof(dev));

    // Consume fuzzer input to populate the register block fields that the
    // ISR is likely to inspect. Use FuzzedDataProvider so we never read
    // out of bounds.
    FuzzedDataProvider fdp(data, size);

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

    // Populate device data fields that influence ISR behaviour.
    dev_data.sbsa          = fdp.ConsumeBool();
    dev_data.clk_freq      = fdp.ConsumeIntegral<uint32_t>();
    dev_data.sw_call_txdrdy = fdp.ConsumeBool();
    dev_data.irq_cb        = nullptr;
    dev_data.irq_cb_data   = nullptr;

    // Wire up the device.
    dev.data   = &dev_data;
    dev.config = nullptr;

    // Point the MMIO accessor at our owned register block.
    mock_regs_ptr = &regs;

    // Invoke the target ISR.
    pl011_isr(&dev);

    // Ensure the mock pointer does not dangle past this invocation.
    mock_regs_ptr = nullptr;

    return 0;
}