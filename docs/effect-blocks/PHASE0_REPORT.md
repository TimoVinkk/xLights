# Effect Blocks — Phase 0 Architecture Report

Repo: `xLightsSequencer/xLights`, branch `master`, commit `0e877d4e069455e84c396a12eb1cca8ac30c83de` (2026‑08‑08).
All line numbers below are grounded in this commit — re‑check them if `master` has moved.

No code was written for this report. This is research only, per the brief.

---

## 1. The rendering path for one normal effect (end to end)

For a single model ("row") being rendered, xLights builds one `RenderJob`
(a class private to `src-core/render/RenderEngine.cpp`) which owns one
`PixelBufferClass* mainBuffer`. `numLayers` for that job is set directly from
the model's effect-layer count:

```
RenderJob::RenderJob(...)                       RenderEngine.cpp:757-762
    mainBuffer = new PixelBufferClass(_ctx);
    numLayers  = rowToRender->GetEffectLayerCount();
    mainBuffer->InitBuffer(*mdl, numLayers, seqData->FrameTime());
```

`PixelBufferClass::InitBuffer` allocates one `LayerInfo` (and one embedded
`RenderBuffer`) per layer (`PixelBuffer.h:100-337`, `PixelBuffer.cpp:1038`).
**One `EffectLayer` in the timeline UI == one array slot in
`PixelBufferClass::layers` == one `RenderBuffer`.** This 1:1 mapping is the
single most important fact for this project (see §9).

Per frame, `RenderJob::ProduceFrame()` (`RenderEngine.cpp:1242`) walks the
layers **top‑index to bottom‑index** (`for (int layer = effectiveNumLayers-1; layer>=0; --layer)`, line 1261) — this order matters for Canvas Mode, see §4):

1. **Effect selection** — `findEffectForFrame(EffectLayer*, frame, lastIdx)`
   (`RenderEngine.cpp:3461`) linear‑scans that layer's `Effect*` vector for the
   one whose `[startTimeMS, endTimeMS)` covers the current frame time.
2. **Settings/palette/time onto the buffer** — `initialize()`
   (`RenderEngine.cpp:3419`) copies the effect's `SettingsMap` and palette
   into `buffer->SetLayerSettings/SetPalette/SetTimes(layer, …)`.
3. **RenderBuffer is *not* created per effect** — it already exists as
   `layers[layer]->buffer` inside `PixelBufferClass`, sized once at job
   creation. Effects render into the *same* buffer object frame after frame
   (this is why `Clear(layer)` (line 1367) exists — it's zeroed between
   effects, not reallocated).
4. **RenderableEffect::Render() draws the effect** — the leaf entry point is:
   ```
   reff->Render(effectObj, settings, *rb);        RenderEngine.cpp:4305 (and 4441/4466/4490)
   ```
   `reff` is a singleton `RenderableEffect` subclass looked up from
   `EffectManager` by `effect->GetEffectIndex()`; `rb` is
   `&layers[layer]->buffer`. `RenderableEffect::Render(Effect*, const
   SettingsMap&, RenderBuffer&)` (`RenderableEffect.h:173`) is a pure virtual
   — every built‑in effect (`BarsEffect`, `PlasmaEffect`, …) implements this
   one method and only touches the `RenderBuffer` it's handed. **This is the
   cleanest, most reusable seam in the whole pipeline** (see §9).
5. **Per‑layer post‑processing** — blur/zoom (`HandleLayerBlurZoom`),
   transitions (`HandleLayerTransitions`), sparkles, HSV/brightness/contrast
   adjustment — all still scoped to that one layer's own buffer.
6. **Layer blending / compositing** — once every layer for the frame has been
   produced, `PixelBufferClass::CalcOutput(frame, validLayers)`
   (`RenderEngine.cpp:1427/1562/2946`) is called once for the whole model.
   Internally this calls `GetMixedColor()` per pixel/node (§2).
7. **Final buffer → channel data** — `PixelBufferClass::GetColors(...)`
   (`RenderEngine.cpp:1602/2948`) copies the composited pixels from
   `CalcOutput` into `SequenceData` (the actual DMX/pixel channel array for
   that frame). This is "the final model buffer."

So the chain is:

```
Effect (data) --findEffectForFrame--> RenderableEffect::Render() fills LayerInfo::buffer
   --> (blur/zoom/transitions, per layer) --> PixelBufferClass::CalcOutput()
   --> GetMixedColor()/mixColors() folds ALL layers of the model, in order
   --> PixelBufferClass::GetColors() --> SequenceData (channels for the frame)
```

RenderCache and RenderBuffer are covered in §5/§2. GPU and frame-parallel
paths (`RenderEngine.cpp` has a `parallel_for`/tier‑2 "Snapshottable" path,
plus `GPURenderUtils.h`/Metal/Vulkan compute) hang additional scheduling
around steps 4–6 but do not change this basic shape; they are file‑local to
`RenderEngine.cpp` and not something a new feature should try to re‑enter
(see §9's "do not reuse RenderJob" recommendation).

---

## 2. How Layer Blending actually works — this is the crux of the project

`PixelBufferClass::GetMixedColor(x, y, c, validLayers, EffectPeriod)`
(`PixelBuffer.cpp:1426`) is the whole blending engine. For one pixel/node:

```cpp
for (int layer = numLayers - 1; layer >= 0; layer--) {      // top layer first
    if (!validLayers[layer]) continue;
    color = layers[layer]->buffer.GetPixel(x, y);            // that layer's own pixel
    // HSV/brightness/contrast adjustment for this layer...
    if (cnt > 0) {
        mixColors(x, y, color, c, layer);                     // fg=color, bg=c (running composite)
    } else {
        c.AlphaBlendForgroundOnto(color);                     // first layer visited seeds c
    }
    cnt++;
}
```

`mixColors()` (`PixelBuffer.cpp:1160`) is a big switch on `layer->mixType`
(`MixTypes` enum, `PixelBuffer.h:25-51`: `Mix_Normal`, `Mix_Mask1/2`,
`Mix_Unmask1/2`, `Mix_TrueUnmask1/2`, `Mix_Shadow_*`, `Mix_Additive`, etc — this
is exactly the "1 is Mask / 2 is Mask / 1 is Unmask" list from the brief). Each
case reads `fg` (this layer's own pixel, already adjusted) and `bg` (the
*entire accumulated composite of every layer already folded in above it*) and
writes the new `bg`, which becomes the running composite for the next
(lower) layer.

**The critical property, confirmed directly from this code:** `bg` at layer
`L` is the fold of *every* layer with index `> L` in `layers[]` — i.e. every
layer above `L` **in the whole model's layer stack**, not "the two layers
either side of a boundary." A `Mix_Mask1` on layer `L` unconditionally zeroes
out the running composite of everything above it, all the way up to whatever
the top-most valid layer was. There is no notion of a sub-range or boundary
anywhere in this loop or in `mixColors()`.

This is exactly the conflict the brief anticipates: if Effect Block's
children (Noise/Sparkles/Bars/Mask) were simply inserted as ordinary
sequential layers between `Background` and `Foreground` in the *same*
`PixelBufferClass::layers[]`, the block's internal `Mask` would fold `Bars`,
`Sparkles`, `Noise`, **and also `Background`**, into itself, and `Foreground`
(rendered afterward, i.e. lower index — wait: iteration is top‑index→bottom,
so whether Background/Foreground are above or below the block depends on
which index they occupy) would then blend on top of whatever came out of that
poisoned mask. There is no way to fix this by choosing mix types more
carefully — the isolation has to be structural, not a setting.

`numLayers`/`layers[]` size is fixed for the whole render job at construction
time from `Element::GetEffectLayerCount()` (§1) — it is **not** re-evaluated
per frame, so any child-layer bookkeeping for a block also cannot vary frame
to frame.

---

## 3. How an effect gets access to the layer above/below it

Two distinct mechanisms, both scoped to the *same* `PixelBufferClass`:

1. **Blending (§2)** — implicit. An effect never asks for "the layer above
   me"; `mixColors()` is called by `GetMixedColor()`'s loop with whatever `c`
   has accumulated so far. The effect (RenderableEffect subclass) has no
   awareness this is happening — mixing happens strictly between
   `RenderableEffect::Render()` calls, at the `PixelBufferClass` level.
2. **Canvas Mode (§4)** — explicit, and the only place an *effect itself*
   (not the blender) can see other layers' already-rendered pixels, via a
   buffer pre-load performed by the engine before `Render()` is called.

There is no API on `RenderBuffer` or `Effect` that lets a leaf effect walk
"the `EffectLayer` above/below" directly; `EffectLayer` doesn't even store a
pointer to sibling layers, only to its parent `Element`
(`GetParentElement()`, `EffectLayer.h:94`). Layer adjacency is purely
positional — `Element::GetEffectLayer(int index)` — and only `RenderJob`/
`PixelBufferClass` (which hold the full ordered array) ever reason about it.

---

## 4. Canvas Mode

`buffer->IsCanvasMix(layer)` gates a special pre-load block in
`ProduceFrame()` (`RenderEngine.cpp:1379-1420`, and the mirrored non-split
path near `RenderEngine.cpp:2722`):

```cpp
if (buffer->IsCanvasMix(layer) && layer < numLayers - 1 && !buffer->IsRenderingDisabled(layer)) {
    auto vl = info.validLayers;
    // default: every layer with index > `layer` that is currently valid
    // is marked partOfCanvas[i] = true, i.e. "visible to this canvas effect"
    // optional "LayersSelected" setting narrows this to a specific subset,
    // and can also request a "Blend" pass that pulls in the *already output*
    // seqData channel values (buffer->SetColors(...), line 1408).
    ...
}
```

Concretely: because layers are processed top-index→bottom-index, "layers
above `layer`" (in *timeline* terms, drawn earlier in this pass) are exactly
the ones with a **higher array index** that have already been folded. Canvas
Mode effectively calls the same `GetMixedColor`/blend machinery early, over a
caller-selected subset of `validLayers`, and stuffs the result into the
canvas layer's own `RenderBuffer` *before* that layer's `RenderableEffect::Render()`
runs, so the canvas effect (e.g. a "Blend"/reveal-style effect) can read
already-composited pixels as its starting canvas.

**Implication for Effect Blocks:** Canvas Mode's "layers above me" is
defined purely in terms of index positions inside the *same*
`PixelBufferClass::layers[]` array the effect's own layer lives in. This is
actually good news for isolation: if an Effect Block is represented as a
single opaque slot in the *parent* `PixelBufferClass` (see §9), a Canvas Mode
effect sitting above the block at the parent level will only ever see the
block's single, already-fully-composited `RenderBuffer` — never its
internals — which is precisely the isolation behaviour we want. Symmetrically,
a Canvas Mode effect placed *inside* the block only sees the block's own
child layers, because it runs against a separate, nested `PixelBufferClass`
that never contains the parent's `Background`/`Foreground` layers at all.

**Explicit unresolved case (per Development Rule 6 — flagging, not
resolving):** the "Blend" sub-option of Canvas Mode reads `seqData` — the
already-*finally rendered* channel output for the frame
(`buffer->SetColors(numLayers, &seqData[frame][0], …)`, line 1408). That data
only exists after the model's `CalcOutput()`/`GetColors()` step has run for
this frame (§1 step 6-7), which for a block's *inner* composition pass has
not happened yet (the inner composition only produces the block's own
sub-result, which then feeds *into* the outer `CalcOutput`). A Canvas
"Blend" effect used **inside** a block therefore cannot correctly get
`seqData` semantics in the first prototype. This should be either disabled
with an explicit runtime warning for effects inside a block, or documented as
an unsupported combination — do not silently let it read stale/wrong
`seqData`.

---

## 5. Render Cache interactions

`Effect::GetFrame(RenderBuffer&, RenderCache&, settings)` /
`Effect::AddFrame(...)` (`Effect.h:197-198`) delegate to
`RenderCache::GetItem(Effect*, settings, RenderBuffer*)`
(`RenderCache.h:101`) which returns/creates a `RenderCacheItem`
(`RenderCache.h:32`) keyed by `Effect* + RenderBuffer*` identity/shape.

The actual cache-hit test, `RenderCacheItem::IsMatch()`
(`RenderCache.cpp:597`), matches on:

```cpp
EffectLayer* el = effect->GetParentEffectLayer();
if (_properties.at("EffectLayer") != el->GetLayerNumber()) return false;   // line 604
Element*  e = el->GetParentElement();
if (_properties.at("Element") != e->GetFullName()) return false;           // line 607
```

**This is a real, concrete conflict for Effect Blocks, not a hypothetical
one.** The cache key is *not* "this Effect object's identity" — it's
`(Element full name, EffectLayer layer number, start/end MS, effect name,
settings, palette)`. It does **not** care which `PixelBufferClass`/
`RenderBuffer` actually did the rendering. Consequences:

- If a child effect inside an Effect Block is a real `Effect` object with a
  real `EffectLayer` parent, that `EffectLayer` needs a `GetLayerNumber()`
  and a parent `Element` with a `GetFullName()`. If the block's internal
  child layers reuse the *same* parent `Element` as the block's host model
  (the simplest thing to do), and their layer numbers happen to collide with
  numbers already used by real top-level layers on that model (or by another
  block on the same model), a normal top-level effect and a block-child
  effect could satisfy `IsMatch()` against each other's cache entries despite
  being rendered into completely different buffers. That would silently
  serve a wrong cached frame.
- Conversely, if child layers are given a synthetic/private `Element` and
  fabricated layer numbers that can never collide with the model's real ones,
  caching becomes correct "for free" — but nothing in `RenderCacheItem`
  currently validates buffer identity/size beyond total pixel count
  (`_frameSize.at(mname) != sizeof(xlColor) * buffer->GetPixelCount()`, line
  624), so a same-size collision across two *different* synthetic elements
  with the same fabricated name would still be a live risk if the naming
  scheme isn't unique.

**Recommendation, flagged rather than silently implemented:** for Phase 1,
disable `RenderCache` entirely for effects rendered inside a block (force
`SupportsRenderCache()`-equivalent off, or simply never call
`GetFrame`/`AddFrame` from the block's render path). This avoids the
collision risk outright at the cost of always re-rendering block children.
Reintroducing caching for blocks is a real, separate design task (needs a
namespaced key, not just avoiding literal string collisions) and should not
be bolted on opportunistically.

---

## 6. XSQ (`.xsq`) serialization of effects/layers

Confirmed from `src-core/render/SequenceElements.cpp`:

- `SequenceElements::LoadEffects(EffectLayer*, type, xml_node, effectStrings, colorPalettes, importing)`
  (`SequenceElements.cpp:672`) reads `<Effect name="" id="" startTime="" endTime=""
  protected="" palette="" ref="" linkedSymbol="">` child nodes of an
  `<EffectLayer>` node (constant `STR_EFFECT = "Effect"`, line 35).
- Settings are either inline as element text, or referenced by index
  (`ref="N"`) into a document-level, deduplicated string pool
  (`effectStrings`) — this is how the file avoids repeating identical
  settings blobs across many effects. Same pattern (`palette`) for color
  palettes via `colorPalettes`.
- There is already a **non-hierarchical cross-reference mechanism** in this
  exact file format: `linkedSymbol` — an `Effect` can carry an id that points
  at a shared, out-of-line `EffectSymbol` definition managed by
  `EffectSymbolManager` (`SequenceElements.cpp:743-753`,
  `Effect::LinkToSymbol`/`ApplySymbolSettings` in `Effect.h:107-113`). This is
  the closest existing precedent in the codebase to "one Effect entry stands
  in for a larger, separately-defined thing" and is worth studying further
  before designing the block's on-disk format, but it fans a *setting*
  change out to every linked effect — it is not a nesting/composition
  mechanism, so it's a precedent for *the XML shape*, not for the render
  semantics.
- I did not find, in `LoadEffects`/its saving counterpart, any existing
  concept of an `<Effect>` node containing *child* `<EffectLayer>` nodes.
  `EffectLayer` nodes today only ever nest directly under `<Element>` /
  `<Strand>` (see the `STR_NODE`/`StrandElement` branch, line 758-765) or
  under a `<TimingLayer>`; nesting an `<EffectLayer>` under an `<Effect>`
  would be new XML shape, not a reuse of an existing pattern, but it *is* a
  natural, additive extension — a new child-node type under `<Effect>`,
  parsed by a recursive call to the very `LoadEffects()`/save routine that
  already exists, with no change to the existing schema for effects that
  don't use it.

**Recommendation:** for the first prototype, store the block's children as
`<EffectLayer>` children directly inside the block's own `<Effect>` XML node,
reusing `LoadEffects()`/its saver unmodified via recursion (matching the
existing `STR_NODE`/strand recursion pattern at line 765). This keeps old
files (with no blocks) byte-identical, satisfies "prefer a representation
that can eventually be stored inside the existing XSQ structure", and avoids
inventing a second file format. The brief also explicitly permits a
simplified representation for prototype-only testing (e.g. child effects as
a single JSON blob in one `E_` setting) if that's faster to get rendering
correctness proven; the tradeoff is that such a blob bypasses `effectStrings`
dedup, the "ref"/palette indirection, and any existing effect-settings
migration/versioning code (`RenderableEffect::adjustSettings`,
`needToAdjustSettings`) that runs against normal `<Effect>` nodes — a child
effect stored as an opaque blob would not participate in future settings
upgrades unless that's reimplemented too. Recommend the real
`<EffectLayer>`-nesting approach even for the prototype; it's not
meaningfully more work than a bespoke blob and it doesn't paint the project
into a corner.

---

## 7. UI classes (inventory only — not modified in Phase 0/1 beyond §9's minimal hook)

From `src-ui-wx/sequencer/`:

| Concern | Class | Notes |
|---|---|---|
| Timeline grid, drag/drop of effects, effect hit‑testing, **context menus** | `EffectsGrid` (`EffectsGrid.h/.cpp`) | Right‑click menu construction is `EffectsGrid.cpp:522-708`, builds a `wxMenu` and calls `PopupMenu()` (line 647/708). Already has a directly analogous precedent: **"Create Symbol from Effect…" / "Link to Symbol" / "Unlink from Symbol"** (lines 596-636) — a meta-operation on the selected effect, added as ordinary menu items next to existing ones. This is the natural insertion point for an experimental "Create Effect Block" / "Edit Effect Block…" item. |
| Effect-layer add/remove/select for a model row | `RowHeading` (`RowHeading.h`), `ElementLayers.h` | Where "add a layer" UI lives for the model's *own* layer stack — not touched for Phase 1, since the block's child layers are private to the block, not exposed as model-level layers (§9). |
| Mix Type ("Normal"/"1 is Mask"/etc.) picker | `BlendingPanel` (`BlendingPanel.h`) | Confirms where `PixelBufferClass::SetMixType`/`MixTypes` (§2) is exposed to the user, per-layer. |
| Effect properties panel | `EffectsPanel.h` | Generic effect-settings panel driven by effect metadata JSON. |
| Buffer size / sub-buffer | `BufferPanel.h`, `SubBufferPanel.h` | Not directly relevant to Phase 1. |
| Top-level sequencer container | `MainSequencer.h` | Owns/wires the grid, row headings, timeline together. |

For Phase 1, per the brief's explicit "acceptable to use an experimental
context-menu item," the only UI change needed is one new `EffectsGrid`
context-menu entry (or two: "Create Effect Block from Selection" and "Edit
Effect Block…") plus the simplest possible child-effect list editor — even a
plain `wxListCtrl`-based modal dialog with "Add/Remove effect" would satisfy
"Create Effect Block / Add effects to block / Render block." No changes to
`RowHeading`, `ElementLayers`, `BlendingPanel`, or the model-level layer
add/remove UI are required for Phase 1.

---

## 8. Minimum set of files/classes needing modification

Grounded in the above, the smallest change set for Phase 1 is:

**New files (all under `src-core/`):**
- `src-core/render/EffectBlock.h/.cpp` — the block's own child-`EffectLayer`
  container + the isolated composition pass (nested `PixelBufferClass`,
  minimal serial CPU-only frame production loop — see §9). This is *not* a
  generic new `Effect` subclass; see §9 for why.
- `src-core/effects/EffectBlockEffect.h/.cpp` — a `RenderableEffect`
  subclass registered in `EffectManager` (new `eff_EFFECTBLOCK` enum value,
  `EffectManager.h:34` area, next to `eff_DUPLICATE`) whose `Render()`
  delegates into `EffectBlock`.

**Existing files requiring small, additive edits:**
- `src-core/effects/EffectManager.h/.cpp` — register the new effect type
  (same pattern as every other built-in effect).
- `src-core/render/Effect.h/.cpp` — add the (optional) pointer/ownership for
  a block's child-layer container on the `Effect` object that hosts the
  block (analogous in spirit to the existing `_linkedSymbolId`/symbol
  machinery, §6) — needs care not to bloat every ordinary `Effect` with an
  unused pointer; likely lives only inside `EffectBlockEffect`'s own
  per-effect cache/state rather than on the base `Effect` class at all (see
  §9 "no RenderableEffect state" note).
- `src-core/render/SequenceElements.cpp` — recursive load/save of the
  block's child `<EffectLayer>` nodes inside `<Effect>` (§6), reusing
  `LoadEffects()`.
- `src-ui-wx/sequencer/EffectsGrid.cpp/.h` — one new context-menu entry +
  handler (§7).
- One new minimal dialog (e.g. `EffectBlockEditorDialog.h/.cpp`) for
  "add/remove child effect" — the simplest possible UI satisfying the
  brief's UI Prototype section.

**Explicitly not touched:** `RenderEngine.h/.cpp`'s `RenderJob`/scheduling
internals, `PixelBuffer.h/.cpp`'s `mixColors`/`GetMixedColor` (reused
verbatim, unmodified, via a second, nested `PixelBufferClass` instance —
§9), `RowHeading`, `ElementLayers`, `BlendingPanel`, GPU/Metal/Vulkan compute
paths, `RenderCache` internals (only *usage* is restricted, not its code,
§5).

---

## 9. Recommended architecture (for discussion — not yet implemented)

**Core idea, directly motivated by §1/§2:** an Effect Block should occupy
exactly **one slot** in the *parent* `PixelBufferClass::layers[]` — i.e. from
the parent model's point of view it is indistinguishable from any other
single effect that fills its `RenderBuffer` for the frame. Internally, that
slot's `RenderableEffect::Render()` implementation drives a **second, nested
`PixelBufferClass`** sized only for the block's own child layers, runs the
exact same `CalcOutput()`/`GetMixedColor()`/`mixColors()` compositing code
(§2) *unmodified* over that nested instance, and then copies the nested
instance's final composited pixels into the `RenderBuffer` it was handed by
the parent.

This gets composition isolation *for free and by construction*, because
`GetMixedColor()`/`mixColors()` already never reach outside the
`PixelBufferClass::layers[]` array they were called on (§2) — the isolation
isn't a new invariant we have to enforce, it already exists at the
`PixelBufferClass` boundary; blocks just need to *be* a `PixelBufferClass`
boundary. Concretely, this means **no changes to `PixelBuffer.h/.cpp` are
required** — the isolation is achieved by never letting a block's children
share the parent's `layers[]` array, not by teaching the blender about
groups/scopes it currently has no concept of.

**Do not reuse `RenderJob`/`ProduceFrame` recursively.** §1 shows the full
per-frame per-layer pipeline (canvas preload, freeze/suppress, persistent
buffers, blur/zoom, transitions, GPU dispatch, tier‑2 frame-parallel
snapshotting) lives in a large, stateful, file-local `RenderJob` class keyed
to one model row, not designed for reentrancy, and likely already running on
a worker thread by the time a leaf `RenderableEffect::Render()` is invoked
(step 4 of §1). Calling back into that machinery from inside a `Render()`
call would risk exactly the "rewrite/entangle the renderer" outcome the brief
warns against, and would be its own significant correctness project (locking,
thread reentrancy, GPU context reuse). Phase 1 should instead implement a
small, self-contained, **serial, CPU-only** "mini frame production" routine
purpose-built for a block's fixed small set of child layers: for the current
absolute frame, for each child `EffectLayer`, find the active `Effect`
(reusing the same linear-scan logic as `findEffectForFrame`, but as new,
independent code — it's ~15 lines, not worth entangling with `RenderJob`),
set that layer's settings/palette/times on the nested buffer, and call
`RenderableEffect::Render()` directly via `EffectManager` (the exact same
call already used at `RenderEngine.cpp:4305`). This is the "temporary
CPU-only implementation" the Performance section explicitly permits,
isolated to `EffectBlock.cpp` and documented there as not GPU/parallel-path
integrated yet.

**Nested blocks (Phase 2) fall out for free** under this design: the child
"effect" that fills one of the nested `PixelBufferClass`'s layer slots can
itself be another `EffectBlockEffect`, which just recurses — one more nested
`PixelBufferClass`, same mechanism, no new concepts.

**Open conflicts to resolve before writing code (per Development Rule 6 —
raising, not silently deciding):**

1. **RenderCache key collision risk (§5)** — needs an explicit decision:
   disable caching for block children in Phase 1 (recommended), or design a
   namespaced key now. Silently reusing today's `Element`/`EffectLayer`
   identity for synthetic child layers risks wrong-frame cache hits.
2. **Canvas Mode "Blend" sub-option inside a block (§4)** — reads
   already-finalized `seqData`, which doesn't exist yet at the point a
   block's inner composition runs. Needs an explicit "unsupported inside a
   block" guard with a user-visible warning, not silent wrong output.
3. **Where does the child-layer container live on `Effect`?** Putting a
   block-specific pointer on the shared `Effect` base class (§8) touches
   every effect in the program for a feature only one effect type uses.
   Alternative: key the child-layer container off the `Effect`'s `GetID()`
   in a side map owned by `EffectBlockEffect`/`EffectManager`, so `Effect.h`
   needs zero new members. This needs a decision before the data model is
   implemented, since it changes the serialization code in §6 too (does
   `SequenceElements::LoadEffects` hand the child nodes to `Effect` directly,
   or to a registry keyed by the effect's id after it's constructed?).
4. **Layer count is fixed at job construction (§2)** — a block's own
   `numLayers` (for its nested `PixelBufferClass`) needs to be fixed at
   render-job build time the same way the model's is, which is straightforward
   for a fixed small child-layer count (matches the "no exposed parameters /
   no reusable presets" Phase 1 scope) but confirms nested blocks with a
   *variable* number of layers per instance are not something to design for
   yet.

None of these block starting Phase 1 — they're solvable, and 1/2/4 have
recommended defaults above — but they should be explicitly agreed rather than
picked implicitly while writing code, per the brief's own rules.

---

## Summary

The render pipeline already has exactly the right shape for this feature:
`RenderableEffect::Render(Effect*, SettingsMap&, RenderBuffer&)` is a clean,
narrow seam that doesn't care what produced its `RenderBuffer`, and
`PixelBufferClass` is already a self-contained composition boundary whose
blending code (`mixColors`/`GetMixedColor`) never looks outside its own
`layers[]` array. An Effect Block is best modeled as **one ordinary
`RenderableEffect` slot at the parent level, backed by a second, nested
`PixelBufferClass` instance reusing the existing blending code unmodified**
— not a new generic `Effect` subclass, and not a recursive call back into
`RenderJob`'s scheduling internals. The main real risks are RenderCache key
collisions and Canvas Mode's "Blend" sub-option, both flagged above with a
recommended safe default (disable/guard) rather than a silent workaround.
