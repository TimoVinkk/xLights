# Effect Blocks — Phase 2 UI plan

Implements the UI section of [DESIGN_LOCK.md](DESIGN_LOCK.md).

## Goal

No popup editor. Create/open/edit Effect Blocks on the timeline like normal layers, with clear “inside block” chrome.

## Architecture

```mermaid
flowchart TD
  subgraph collapsed [Collapsed]
    HostEff[Effect Block host on model layer]
  end
  subgraph open [Opened via Shift+double-click]
    HostEff2[Host effect remains]
    ViewRows[Temporary Row_Information_Struct rows]
    ChildL[EffectBlock Registry child EffectLayers]
    ViewRows --> ChildL
  end
  HostEff -->|Shift+DClick| open
  open -->|Shift+DClick or collapse| collapsed
```

- **View-only rows:** extend `PopulateVisibleRowInformation` / `Row_Information_Struct` with a pointer or flag for “block child layer” (e.g. `Effect* blockHost` + `int blockChildLayerIndex`) without adding layers to `Element::mEffectLayers`.
- **Hit-testing / drag / paint:** `EffectsGrid` resolves `GetEffectLayer` from that flag → `EffectBlock::Registry().ChildLayers(hostId)[i]` instead of `element->GetEffectLayer(i)`.
- **Row headings:** paint distinct label (e.g. `Block: Layer N`) and nestDepth; context menu offers Insert Effect Block Layer when row is a block child.

## Implementation waves

| Wave | Work | Primary files |
|------|------|----------------|
| 0 | Design lock (done) + remove dialog from happy path once expand works | docs |
| 1 | Create rules: single → layer-count dialog; multi → distinct layers; cross-model disable/error | `EffectsGrid.cpp` |
| 2 | Visible-row injection for open block + paint/label | `SequenceElements.*`, `RowHeading.*` |
| 3 | Shift+double-click open/close on host effect | `EffectsGrid::mouseLeftDClick` |
| 4 | Grid edit path uses block child layers when row is block-scoped | `EffectsGrid.cpp` |
| 5 | RowHeading insert/delete Effect Block layer | `RowHeading.cpp` |
| 6 | Delete `EffectBlockEditorDialog` from create/edit; keep file only if unused | dialog + vcxproj |

## Create algorithm (locked)

1. Collect selection via `GetSelectedEffects()` (fallback: right-click / `mSelectedEffect`).
2. If empty → return.
3. Resolve parent `Element*` for each; if more than one distinct model element → grey out menu / error.
4. If selection size == 1 → `wxGetNumberFromUser` layers (1…8); create empty child layers.
5. If selection size > 1 → group by source `EffectLayer*`; one child layer per group; move effects into registry layers; delete originals from model layers; host on the layer of the “primary” selected effect (right-click target or first), span = min start…max end of moved effects (or keep host timing if converting one existing effect under multi-pack — prefer union).
6. Mark dirty + undo step.

## Open / close

- Track `Effect* _openedEffectBlock` (or host id) on `EffectsGrid` / `SequenceElements`.
- Shift+double-click host: toggle open; call `PopulateVisibleRowInformation` + refresh headings/grid.
- Only one block open at a time in Phase 2 (simplest).

## Test checklist (manual)

- [ ] Single effect → layer count prompt → N empty (or seeded) child layers; open shows N rows
- [ ] Multi effects same layer → 1 child layer; effects keep times
- [ ] Multi effects two model layers same model → 2 child layers
- [ ] Multi effects two models → menu disabled or error
- [ ] Shift+double-click open/close; edit On/ColorWash on child row; render shows isolation
- [ ] Insert Effect Block layer from row menu; max 8
- [ ] Save/reload XSQ keeps children
