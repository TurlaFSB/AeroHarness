#include <cstdint>
#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>

#include "pl011_poll_out.h"
#include "common_stubs.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size == 0) {
        return 0;
    }

    FuzzedDataProvider fdp(data, size);

    /* Owned register block, filled from fuzzer input. */
    static struct pl011_regs regs;
    memset(&regs, 0, sizeof(regs));

    /* Fill the flag register from fuzzer input so the poll loop can
     * observe TXFF set/clear and terminate. */
    regs.fr = fdp.ConsumeIntegral<uint32_t>();

    /* Fill the data register and a few other registers for good measure. */
    regs.dr = fdp.ConsumeIntegral<uint32_t>();
    regs.cr = fdp.ConsumeIntegral<uint32_t>();
    regs.lcr_h = fdp.ConsumeIntegral<uint32_t>();
    regs.ibrd = fdp.ConsumeIntegral<uint32_t>();
    regs.fbrd = fdp.ConsumeIntegral<uint32_t>();

    /* Point the MMIO accessor at our register block. */
    mock_regs_ptr = &regs;

    /* Zero-initialised driver data. */
    static struct pl011_data dev_data;
    memset(&dev_data, 0, sizeof(dev_data));

    /* Consume remaining bytes into the driver data fields we can safely set. */
    dev_data.sbsa = fdp.ConsumeBool();
    dev_data.clk_freq = fdp.ConsumeIntegral<uint32_t>();
    dev_data.sw_call_txdrdy = fdp.ConsumeBool();

    /* Build a device whose .data points at our driver data. */
    struct device dev;
    memset(&dev, 0, sizeof(dev));
    dev.data = &dev_data;
    dev.config = nullptr;

    /* Consume the character to transmit. */
    unsigned char c = fdp.ConsumeIntegral<unsigned char>();

    /* Ensure TXFF is clear so the poll loop can make progress and exit. */
    regs.fr &= ~PL011_FR_TXFF;

    pl011_poll_out(&dev, c);

    return 0;
}