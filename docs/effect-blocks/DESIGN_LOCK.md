# Effect Blocks — design lock (Phase 1)

Decisions from Phase 0 report §9. Change only via explicit agreement on `effect-blocks`.

## Data model

- **Child layers:** stored in a **side map keyed by `Effect::GetID()`**, owned by `EffectBlock` / `EffectBlockEffect`.
- **No new fields** on base class `Effect`.

## Render (Phase 1 prototype)

- **Isolation:** nested `PixelBufferClass`; reuse existing `CalcOutput` / blending unchanged on parent stack.
- **Mini pipeline:** serial CPU-only loop inside `EffectBlock.cpp` (no recursive `RenderJob`).
- **Max child layers:** 8 (fixed for prototype).
- **RenderCache:** disabled for all effects rendered inside a block.

## Canvas Mode

- Canvas **Blend** (reads finalized `seqData`) is **unsupported inside a block** — show a user-visible warning if selected; do not silently use stale data.

## Serialization (target)

- Child layers as nested `<EffectLayer>` nodes under the block’s `<Effect>` in XSQ, reusing `LoadEffects()` recursively (Phase 1 serialize agent).

## Foundation status

- [x] `eff_EFFECTBLOCK` registered in `EffectManager`
- [x] Stub `Effect Block` renderable effect (clears buffer; nested pipeline pending)
- [ ] Nested render pipeline implemented
- [ ] XSQ load/save for block children
- [x] UI: experimental context menu entry (full editor pending)
