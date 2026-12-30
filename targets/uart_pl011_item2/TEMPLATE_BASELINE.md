# Fixed-template baseline (no LLM)

The harnesses committed under `output/` were written by the pipeline's offline
fallback template (`offline_smoke_test: true` in `output/item2_report.json`).
The template uses no LLM. It passed the smoke test for 15 of 18 targets and
failed `pl011_fifo_read`, `pl011_irq_callback_set` and `pl011_set_baudrate`.

## Reproduce the coverage figures

    python3 coverage_item2.py --out-root targets/uart_pl011_item2/output --runs 20000

No API key is needed. Measured with clang 18.

## Result (17 targets, excluding `pl011_set_baudrate`)

The two failed targets in this set count as zero coverage.

| | Covered | Total | Percent |
|---|---|---|---|
| Lines | 102 | 149 | 68.5 |
| Branches | 23 | 80 | 28.8 |

The script reports the 15 passing targets. The totals add the two failed
targets to the denominator: 13 lines and 4 branches.
