# TimoVinkk/xLights — Effect Blocks fork

Experimental **Effect Blocks** work happens on branch **`effect-blocks`**, not on upstream `master`.

- **Origin:** https://github.com/TimoVinkk/xLights  
- **Upstream:** https://github.com/xLightsSequencer/xLights  

## Docs

| File | Purpose |
|------|---------|
| [docs/effect-blocks/PROJECT_BRIEF.md](docs/effect-blocks/PROJECT_BRIEF.md) | Feature goals and phases |
| [docs/effect-blocks/PHASE0_REPORT.md](docs/effect-blocks/PHASE0_REPORT.md) | Architecture research (no code) |
| [docs/effect-blocks/AGENT_COORDINATION.md](docs/effect-blocks/AGENT_COORDINATION.md) | Parallel agent waves and path ownership |
| [docs/effect-blocks/DESIGN_LOCK.md](docs/effect-blocks/DESIGN_LOCK.md) | Locked design decisions (render + Phase 2 UI) |
| [docs/effect-blocks/PHASE2_UI.md](docs/effect-blocks/PHASE2_UI.md) | Timeline-native Effect Block UI plan |

## Build (no local compiler required)

1. Push to **`effect-blocks`**.
2. Open **Actions → Effect Blocks Windows CI**.
3. Download artifact **`xLights_Exe`** from a green run.

Or run locally: `scripts\dev\run-from-artifact.bat` after extracting the artifact.

## Dev scripts

See [scripts/dev/README.md](scripts/dev/README.md).
