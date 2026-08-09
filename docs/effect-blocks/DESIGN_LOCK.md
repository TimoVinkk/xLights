# Effect Blocks — design lock

Decisions from Phase 0 report §9 + Phase 2 UI vision (2026-08-09). Change only via explicit agreement on `effect-blocks`.

## Data model

- **Child layers:** stored in a **side map keyed by host `Effect*`**, owned by `EffectBlock` registry.
- **No new fields** on base class `Effect`.
- Child layers are **not** real model `Element` layers; they must not appear in `Element::mEffectLayers`.
- Do **not** key by `Effect::GetID()` alone — IDs are layer-local and collide across layers.

## Render (Phase 1 prototype)

- **Isolation:** nested `PixelBufferClass`; reuse existing `CalcOutput` / blending unchanged on parent stack.
- **Mini pipeline:** serial CPU-only loop inside `EffectBlock.cpp` (no recursive `RenderJob`).
- **Max child layers:** 8 (fixed for prototype).
- **RenderCache:** disabled for all effects rendered inside a block.

## Canvas Mode

- Canvas **Blend** (reads finalized `seqData`) is **unsupported inside a block** — show a user-visible warning if selected; do not silently use stale data.
- Normal Canvas inside a block only sees **other child layers in the same block**.

## Serialization

- Child layers as nested `<EffectLayer>` nodes under the block’s `<Effect>` in XSQ, reusing `LoadEffects()` recursively.

## UI (Phase 2 — locked)

Replace the modal `EffectBlockEditorDialog`. Editing is **timeline-native**.

### Open / close

- **Shift+double-click** an Effect Block host effect **opens** it.
- Open = insert **temporary visible rows** under that model, grouped with the host block (decision **1A**).
- Rows look like normal model effect layers but are **visually marked** as Effect Block layers (label / nest depth / color cue).
- Closing (Shift+double-click again, or explicit collapse) **removes those rows from the view**; child data stays in `EffectBlock::Registry()`.
- While open, user can add/move/edit/delete effects on those rows with the normal timeline tools.

### Create

- Context menu: **Create Effect Block** (no full editor dialog).
- **Single effect selected:** prompt **how many child layers?** (1…`kMaxChildLayers`), convert that effect into the host block, create that many empty child layers (optionally seed layer 0 with a white On spanning the host time — keep for smoke tests).
- **Multiple effects selected:**
  - All must belong to the **same model element**. If not → **disable/grey out** the menu item when detectable; if invoked anyway → **error message**, do not create.
  - Child layer count = number of **distinct source `EffectLayer`s** among the selection (several effects on one layer at different times → one child layer).
  - Pack selected effects into those child layers (preserve relative timing; host block span = union of selected times on the chosen host layer).
  - Remove the packed effects from their original model layers after move into the block (with undo).
- **Already an Effect Block:** Shift+double-click opens/closes; context menu can say **Edit / Open Effect Block** (no layer-count dialog).

### Add child layer

- Right-click an **open Effect Block child layer row** → **Insert Effect Block layer** Above/Below (mirror existing model layer insert in `RowHeading`), capped at `kMaxChildLayers`.

### Explicitly not Phase 2 UI

- Modal layer/effect list dialog (`EffectBlockEditorDialog`) — remove from create/edit path once timeline expand works.
- Nested Effect Blocks inside a block (still unsupported in render).

## Foundation / Phase 1 status

- [x] `eff_EFFECTBLOCK` registered in `EffectManager`
- [x] Nested render pipeline (mini CPU loop)
- [x] XSQ nested child layer load/save hooks
- [x] Experimental context menu + dialog (to be replaced by Phase 2 UI)
