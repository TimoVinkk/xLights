# Effect Blocks — Phase 1 manual test checklist

From [PROJECT_BRIEF.md](PROJECT_BRIEF.md) Tests 1–5. Run against a Windows CI build (`xLights_Exe` artifact) or local build on branch `effect-blocks` after Render + Serialize + UI merges.

## Prerequisites

- Sequence with at least one model (e.g. matrix or tree).
- Effect Block on a layer with child effects populated (via experimental UI / XSQ once Serialize lands).
- Render preview or full sequence render.

## Test 1 — Basic composition

**Setup:** One Effect Block with two child layers (e.g. solid Red on one layer, solid Blue on another, normal blend).

**Steps:**

1. Place the block on a model layer spanning several seconds.
2. Render preview for a frame where both child effects are active.
3. Compare block output to the same two effects composed on a standalone two-layer model (reference).

**Pass:** Block output matches the reference composite (colors / blend), not a single child only.

## Test 2 — Isolation

**Setup:** Parent model layers: Background → Effect Block → Foreground. Inside the block: effects plus a mask/unmask blend (e.g. “1 is Mask”) that would affect “everything below” if it were on the parent stack.

**Steps:**

1. Render a frame where background and foreground are clearly visible outside the block.
2. Toggle or change the mask inside the block only.
3. Re-render the same frame.

**Pass:** Background and foreground pixels unchanged when only in-block mask settings change; mask affects only in-block layers.

## Test 3 — Empty block

**Setup:** Effect Block with zero child layers (or no active child effects for the current time).

**Steps:**

1. Render preview at a frame inside the block’s time range.

**Pass:** No crash; block layer is cleared or otherwise safe (no garbage / no parent corruption).

## Test 4 — Existing sequence compatibility

**Setup:** Open a normal sequence with **no** Effect Blocks (pre-fork or unchanged XSQ).

**Steps:**

1. Render full sequence or a representative section.
2. Optionally compare output to a known-good render from before Effect Blocks (same build minus feature, or upstream).

**Pass:** Identical or indistinguishable output; no new warnings/errors for ordinary effects.

## Test 5 — Multiple blocks

**Setup:** Same parent model: Block A, Block B, Block C on separate layers (with distinct child content).

**Steps:**

1. Render a frame where all three blocks are active.
2. Change child content in Block B only; re-render.

**Pass:** A and C outputs unchanged; B reflects its edit; blocks do not cross-contaminate.

## Known Phase 1 limitations (Render)

- Nested Effect Blocks inside a block: not supported (logged warning, layer cleared).
- Canvas Mode with LayersSelected ending in `Blend`: unsupported inside a block (logged warning, no seqData preload).
- Child render path is CPU-oriented mini-pipeline; no RenderCache for children; no recursive `RenderJob`.
- Max 8 child layers per block (`EffectBlock::kMaxChildLayers`).
