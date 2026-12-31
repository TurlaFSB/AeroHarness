#include <cstdint>
#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>

#include "pl011_poll_in.h"

/* ------------------------------------------------------------------ */
/* Fuzzer entry point.                                                 */
/*                                                                    */
/* All required types (uart_config, k_spinlock, pl011_regs,           */
/* pl011_data, get_uart, etc.) are provided by the target headers     */
/* (common_stubs.h / uart_pl011_registers.h). We must NOT redefine    */
/* them here, otherwise we get redefinition errors.                   */
/* ------------------------------------------------------------------ */

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (data == nullptr) {
        return 0;
    }

    FuzzedDataProvider fdp(data, size);

    /* Obtain the mock register block used by the target implementation. */
    volatile struct pl011_regs *regs = get_uart(nullptr);
    if (regs == nullptr) {
        return 0;
    }

    /* Zero-initialize the mock register block. */
    std::memset((void *)regs, 0, sizeof(struct pl011_regs));

    /* Build a device context with a valid data pointer. */
    struct pl011_data dev_data;
    std::memset(&dev_data, 0, sizeof(dev_data));

    struct device dev;
    std::memset(&dev, 0, sizeof(dev));
    dev.data = &dev_data;

    /* Consume fuzzer bytes to drive the register state. */
    if (fdp.remaining_bytes() >= sizeof(uint32_t)) {
        regs->dr = fdp.ConsumeIntegral<uint32_t>();
    }
    if (fdp.remaining_bytes() >= sizeof(uint32_t)) {
        regs->fr = fdp.ConsumeIntegral<uint32_t>();
    }
    if (fdp.remaining_bytes() >= sizeof(uint32_t)) {
        regs->cr = fdp.ConsumeIntegral<uint32_t>();
    }
    if (fdp.remaining_bytes() >= sizeof(uint32_t)) {
        regs->rsr = fdp.ConsumeIntegral<uint32_t>();
    }
    if (fdp.remaining_bytes() >= sizeof(uint32_t)) {
        regs->imsc = fdp.ConsumeIntegral<uint32_t>();
    }
    if (fdp.remaining_bytes() >= sizeof(uint32_t)) {
        regs->mis = fdp.ConsumeIntegral<uint32_t>();
    }

    /* Ensure the UART is enabled and RX is enabled so the poll path
     * proceeds past the early-return checks. */
    regs->cr |= (PL011_CR_UARTEN | PL011_CR_RXE);

    /* Occasionally clear the RXFE bit so a byte is considered available. */
    if (fdp.ConsumeBool()) {
        regs->fr &= ~static_cast<uint32_t>(PL011_FR_RXFE);
    } else {
        regs->fr |= static_cast<uint32_t>(PL011_FR_RXFE);
    }

    /* Configure the data struct fields. */
    if (fdp.remaining_bytes() >= sizeof(uint32_t)) {
        dev_data.clk_freq = fdp.ConsumeIntegral<uint32_t>();
    }
    if (fdp.remaining_bytes() >= 1) {
        dev_data.sbsa = fdp.ConsumeBool();
    }
    if (fdp.remaining_bytes() >= 1) {
        dev_data.sw_call_txdrdy = fdp.ConsumeBool();
    }

    /* Output character buffer. */
    unsigned char c = 0;

    /* Invoke the target API. */
    (void)pl011_poll_in(&dev, &c);

    return 0;
}