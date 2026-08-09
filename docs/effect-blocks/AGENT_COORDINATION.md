# Effect Blocks — agent coordination

**Integration repo:** https://github.com/TimoVinkk/xLights  
**Integration branch:** `effect-blocks` (all feature work merges here)

## Setup checklist

- [x] Fork cloned locally; `origin` = TimoVinkk/xLights, `upstream` = xLightsSequencer/xLights
- [x] Branch `effect-blocks` created
- [x] Coordination + design lock docs on branch
- [x] Dedicated Windows CI workflow green on `effect-blocks` ([run #1](https://github.com/TimoVinkk/xLights/actions/runs/31306471261); **xLights_Exe** artifact published ~192 MB)
- [x] Artifact `xLights_Exe` downloaded and smoke-run on Windows (extract to `artifacts/xLights_Exe/`; CI zip is flat with `Xlights.exe` at root)

## Waves (Phase A — workspace)

| Wave | Mode | Branch pattern | Status |
|------|------|----------------|--------|
| 0 Bootstrap | serial | `effect-blocks` | done locally |
| 1 CI / Docs / Scripts / Cursor | parallel | `setup/*` | merged on `effect-blocks` |
| 2 Integrator | serial | merge → `effect-blocks` | CI green; artifact smoke test pending |

## Waves (Phase B — Effect Blocks)

| Wave | Mode | Owner paths |
|------|------|-------------|
| 0 Foundation | serial | `EffectBlock*`, `EffectBlockEffect*`, `EffectManager*`, `Xlights.vcxproj` |
| 1 Render | parallel | `EffectBlock.cpp`, `EffectBlockEffect.cpp` (render only) |
| 1 Serialize | parallel | `SequenceElements.cpp` (block child XML only) |
| 1 UI | parallel | `EffectsGrid.*`, `EffectBlockEditorDialog.*` |
| 2 Integrator | serial | merge order: Render → Serialize → UI |

## Do not touch (unless assigned)

- `RenderEngine.cpp` / `RenderJob` internals
- `PixelBuffer.cpp` (`mixColors`, `GetMixedColor`)
- `RowHeading`, `ElementLayers`, `BlendingPanel`
- Upstream `win_CI.yml` (use `effect-blocks-win-ci.yml` instead)

## Agent prompt template

```text
You are Agent <ID> on TimoVinkk/xLights branch <branch>.
Read docs/effect-blocks/AGENT_COORDINATION.md and DESIGN_LOCK.md first.
You may ONLY modify: <paths>.
Do NOT modify: <forbidden>.
Verify: push to origin and ensure "Effect Blocks Windows CI" passes on GitHub Actions.
```
