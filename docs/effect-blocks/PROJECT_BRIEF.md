# Codex Project Brief — xLights Effect Blocks

## Project

Modify the current xLights source code to prototype a new feature called **Effect Blocks**.

Repository:

`https://github.com/xLightsSequencer/xLights`

Work against the current `master` branch.

The feature is initially for a **private experimental fork**. Do not optimize for upstream acceptance yet.

---

# Core Concept

An Effect Block is a container that allows multiple existing xLights effects/layers to be rendered as an isolated composition.

Example:

```text
Normal xLights composition:

Layer 1: Background
Layer 2: Effect Block
Layer 3: Foreground


Effect Block:

Layer 1: Noise
Layer 2: Sparkles
Layer 3: Bars
Layer 4: Masking / blending
```

The important property is:

```text
Child effects
      ↓
isolated RenderBuffer
      ↓
child layer blending
      ↓
Effect Block output
      ↓
parent composition
```

The child effects must not directly modify or participate in the parent's layer composition.

For example, a `1 is Mask`, `2 is Mask`, `1 is Unmask`, etc. operation inside the block must operate on the block's internal composition rather than unrelated effects outside the block.

---

# Important Architectural Context

The current source has a clear rendering architecture around:

```text
Effect
EffectLayer
RenderBuffer
RenderEngine
RenderContext
RenderableEffect
```

`EffectLayer` owns a collection of `Effect` instances and provides timeline/layer management.

`RenderBuffer` is the buffer abstraction used for rendering effect data.

`RenderEngine` is responsible for the current rendering pipeline and should be treated as performance-critical. The current code includes parallel rendering and GPU rendering paths.

`RenderContext` provides access to sequence elements, models, EffectManager, rendering requests and other render-related state.

Do not assume that creating a new generic "Effect" class is the correct solution.

First understand how the existing renderer schedules and composites `EffectLayer` objects.

---

# Phase 0 — Research Only

Before modifying any source files:

1. Trace the complete rendering path for a normal effect.

2. Identify:
   - where the `Effect` is selected for a frame
   - where its `RenderBuffer` is created/obtained
   - where `RenderableEffect` renders into the buffer
   - where the layer is blended with another layer
   - where the final model buffer is produced

3. Identify exactly how the existing Layer Blending implementation works.

4. Identify how an effect gets access to the layer above/below it.

5. Identify how Canvas Mode works and whether an Effect Block would need to preserve Canvas Mode semantics internally.

6. Identify how Render Cache interacts with:
   - effects
   - layers
   - blending
   - RenderBuffers

7. Identify all relevant serialization code for effects in XSQ files.

8. Identify the UI classes responsible for:
   - adding effects
   - displaying effect layers
   - selecting layers
   - context menus
   - layer/timeline editing

9. Identify the minimum set of files/classes that would need modification.

**Do not write code during Phase 0.**

Produce a short architecture report first.

Do not guess class names or behaviour. Base conclusions on the current source.

---

# Phase 1 — Minimal Effect Block

After the architecture has been understood, implement the smallest useful prototype.

The first version should support:

```text
Effect Block
    ├── child effect
    ├── child effect
    └── child effect
```

The block should render its children into an isolated buffer.

Conceptually:

```text
Parent RenderBuffer
       │
       ├── normal effect
       │
       └── Effect Block
              │
              └── Block RenderBuffer
                    ├── Child Effect A
                    ├── Child Effect B
                    └── Child Effect C
              │
              └── Block Output
       │
       └── continue parent composition
```

The block output must then be composited into the parent exactly once.

---

# Critical Requirement

The Effect Block must have **composition isolation**.

This is the reason for the feature.

Example:

```text
Parent:

Background
Effect Block
Foreground
```

Inside:

```text
Effect Block:

Effect A
Effect B
Mask
Effect C
```

The mask must operate only on the block's internal composition.

It must not accidentally mask/unmask:

```text
Background
Foreground
```

or any other parent-level effect.

---

# Do Not Initially Implement

Do NOT implement these in the first version:

- Nested Effect Blocks
- Reusable Effect Block presets
- Exposed parameters
- Custom block UI
- Block libraries
- Import/export
- Fancy timeline navigation
- New block-level effects

First prove that the rendering isolation works.

---

# UI Prototype

For the first prototype, use the simplest UI that allows the feature to be tested.

It is acceptable to use an experimental context-menu item or similarly minimal UI.

The important thing is to get:

```text
Create Effect Block
Add effects to block
Render block
```

working before spending time on UI design.

---

# Timeline/Data Model

Investigate how existing `EffectLayer` and `Effect` objects are serialized and represented.

Do not create a completely separate sequence format unless absolutely necessary.

Prefer a representation that can eventually be stored inside the existing XSQ structure.

However, for the first prototype, it is acceptable to use a deliberately simple representation if that makes testing the renderer easier.

Document the tradeoff.

---

# Existing Layer Behaviour

The contents of an Effect Block should continue using existing xLights functionality wherever possible.

Do not reimplement existing effect rendering.

For example, if a child contains:

```text
Noise
Sparkles
Bars
```

those should still be normal xLights effects.

The block should provide the composition boundary around them.

Likewise, existing Layer Blending behaviour should be reused rather than duplicated.

---

# Canvas Mode

Treat Canvas Mode separately from normal layer blending.

Do not assume Canvas Mode and an isolated Effect Block are equivalent.

Investigate how Canvas Mode obtains access to previous layers and determine what "previous layer" should mean inside an Effect Block.

For the first prototype:

- Preserve existing behaviour where possible.
- If a particular Canvas Mode effect cannot safely operate inside a block, explicitly document it rather than silently producing incorrect output.

---

# Performance

The current xLights renderer has CPU parallelism and GPU rendering paths.

Do not implement Effect Blocks by globally disabling:

- GPU rendering
- parallel rendering
- render cache

unless this is temporarily required for a proof of concept.

If a temporary CPU-only implementation is necessary, clearly isolate it and document it so it can later be integrated properly into the existing render pipeline.

Current xLights releases specifically contain GPU layer-blending and render-cache optimizations, so performance regressions should be treated as an architectural issue rather than ignored.

---

# Testing

Create a small set of deterministic rendering tests or test fixtures.

At minimum test:

### Test 1 — Basic composition

```text
Block
├── Red effect
└── Blue effect
```

Verify that the block produces the expected composite output.

### Test 2 — Isolation

```text
Parent
├── Background
├── Block
└── Foreground
```

Put masking/blending inside the block.

Verify that the block's masking does not modify the parent effects.

### Test 3 — Empty block

An empty block should render safely.

### Test 4 — Existing sequence compatibility

Existing sequences with no Effect Blocks must render exactly as before.

### Test 5 — Multiple blocks

```text
Parent
├── Block A
├── Block B
└── Block C
```

Verify that the blocks do not interfere with one another.

---

# Phase 2 — Nested Blocks

Only after Phase 1 works correctly:

```text
Block A
├── Effect
├── Block B
│   ├── Effect
│   └── Effect
└── Effect
```

Nested blocks should simply create another isolated composition context.

Conceptually:

```text
Parent Buffer
    │
    └── Block A Buffer
          │
          ├── Effect
          │
          └── Block B Buffer
                │
                ├── Effect
                └── Effect
```

Avoid introducing recursion into the renderer unless it fits naturally into the existing architecture.

---

# Development Rules

## 1. Inspect before modifying

Never guess how xLights works.

Use the actual source.

## 2. Small commits

Use separate commits for meaningful stages:

```text
research
basic block data model
basic block rendering
block isolation
UI prototype
serialization
nested blocks
```

## 3. Keep existing effects untouched

Avoid modifying individual effect implementations unless absolutely necessary.

The feature should primarily operate around the existing rendering/layer architecture.

## 4. Don't rewrite the renderer

Prefer adding a composition abstraction around existing rendering behaviour rather than replacing the current render pipeline.

## 5. Compile frequently

After every significant architectural change:

```text
compile
run tests
launch xLights
test manually
```

## 6. Explain uncertainty

If the existing architecture makes an assumption that conflicts with Effect Blocks, stop and explain the conflict before creating a workaround.

---

# Definition of Success

The first successful prototype should allow:

```text
Parent timeline

[ Background ] [ EFFECT BLOCK ] [ Foreground ]


Effect Block

[ Noise ]
[ Sparkles ]
[ Bars ]
[ Mask ]
```

and produce a result where:

**the Noise/Sparkles/Bars/Mask composition behaves as one isolated render result.**

The most important demonstration is:

> A mask/unmask operation inside the Effect Block can be used freely without affecting effects outside the block.

Once that works reliably, the project has proven the core concept.