# PDC-VST

A VST3 host plugin that keeps time-dependent effects in step after latent plugins. It hosts a chain of plugins and feeds each one a sidechain, MIDI triggers and song position delayed by the latency ahead of it.

See the [problem statement](docs/problem-statement.md) for the full background and design.

## Layout

| Folder | Contents |
| --- | --- |
| `docs/` | Problem statement, research, test plans and decision records |
| `docs/research/` | Dated research notes, one per question |
| `docs/test-plans/` | Hands-on tests in Live 12 and other hosts |
| `docs/decisions/` | Architecture decision records (ADRs) |
| `src/host/` | Host mode: hosts the chain and applies per-plugin timing |
| `src/sender/` | Sender mode (v2): sends audio from trigger tracks to the host |
| `src/common/` | Code shared by both modes (timing, delay lines, registry) |
| `profiles/` | Host profile data files (wording, defaults, chain direction per DAW) |
| `tests/` | Unit and timing tests |
| `tools/` | Build scripts and measurement helpers |

## Status

Research phase. No code yet.
