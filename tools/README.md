# Tools

Standard-library Python 3 only. Run with `python -I` from the repo root.

| Script | Does |
| --- | --- |
| `make_test_signals.py` | Writes the sample-accurate WAVs the Live test plans use (clicks on beats, DC "bass") |
| `measure_offsets.py` | Reads an export and prints each beat's click or duck offset from the grid, in samples |
| `wavio.py` | WAV reading (PCM 16/24/32, float 32/64, extensible) and 24-bit writing, used by both |

See [docs/test-plans/method.md](../docs/test-plans/method.md).
