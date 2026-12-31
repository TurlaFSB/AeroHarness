# Three primary PL011 functions through the automated loop

`pl011_poll_in`, `pl011_poll_out` and `pl011_isr`, run on 26 December 2026 at
commit `88370107f`.

| Condition | Folder under `output/` | Passed | Lines | Branches |
|---|---|---|---|---|
| Fixed template, no LLM | top level | 3 of 3 | 27/41 | 7/18 |
| DeepSeek V4.1 Flash with convention note | `..._convnote_...` | 3 of 3, first attempt | 35/41 | 14/18 |
| DeepSeek V4.1 Flash without note | folder without `convnote` | 1 of 3 | poll_in 0/18; the other two failed | |

Per-function figures are in `coverage_template.txt`, `coverage_note.txt` and
`coverage_nonote.txt`. To measure a results folder again:

    python3 cov3.py output

Binaries are not committed.
