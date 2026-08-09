/***************************************************************
 * Effect Blocks prototype — TimoVinkk/xLights fork (effect-blocks)
 *
 * Phase 1 render: serial CPU-only mini frame loop (no RenderJob).
 * Nested PixelBufferClass reuses CalcOutput / GetMixedColor unchanged.
 * RenderCache is not used for child effects (DESIGN_LOCK.md).
 **************************************************************/

#include "EffectBlock.h"

#include "../effects/EffectManager.h"
#include "../effects/RenderableEffect.h"
#include "../utils/Parallel.h"
#include "../utils/UtilClasses.h"
#include "../utils/string_utils.h"
#include "Effect.h"
#include "EffectLayer.h"
#include "Element.h"
#include "GPURenderUtils.h"
#include "PixelBuffer.h"
#include "RenderBuffer.h"
#include "RenderContext.h"
#include "models/Model.h"

#include <atomic>
#include <algorithm>
#include <cstring>
#include <spdlog/spdlog.h>
#include <vector>

namespace {

Effect* FindEffectForFrame(EffectLayer* layer, int frame, int frameTimeMs, int& lastIdx)
{
    if (layer == nullptr) {
        return nullptr;
    }
    const int time = frame * frameTimeMs;
    for (int e = lastIdx; e < layer->GetEffectCount(); ++e) {
        Effect* effect = layer->GetEffect(e);
        const int st = effect->GetStartTimeMS();
        const int et = effect->GetEndTimeMS();
        if (et > time && st <= time) {
            lastIdx = e;
            return effect;
        }
    }
    return nullptr;
}

void LoadSettingsMap(Effect* effect, SettingsMap& settingsMap)
{
    settingsMap.clear();
    if (effect != nullptr) {
        effect->CopySettingsMap(settingsMap, true);
    }
}

void InitializeLayer(int layer, int frame, Effect* el, SettingsMap& settingsMap, PixelBufferClass* buffer)
{
    bool layerEnabled = true;
    if (el == nullptr || el->GetEffectIndex() == -1) {
        settingsMap.clear();
        layerEnabled = false;
    } else {
        EffectLayer* parentLayer = el->GetParentEffectLayer();
        if (parentLayer != nullptr) {
            Element* parentEl = parentLayer->GetParentElement();
            if (parentEl != nullptr) {
                layerEnabled = !parentEl->IsRenderDisabled();
            }
        }
        LoadSettingsMap(el, settingsMap);
    }
    buffer->SetLayerSettings(layer, settingsMap, layerEnabled);
    if (el != nullptr) {
        xlColorVector newcolors;
        xlColorCurveVector newcc;
        el->CopyPalette(newcolors, newcc);
        buffer->SetPalette(layer, newcolors, newcc);
        buffer->SetTimes(layer, el->GetStartTimeMS(), el->GetEndTimeMS());
    }
    (void)frame;
}

// Canvas Mode "Blend" reads finalized seqData — unsupported inside a block (DESIGN_LOCK.md).
bool LayerSelectedIncludesCanvasBlend(const SettingsMap& settings)
{
    const std::string selected = settings.Get("LayersSelected", "");
    if (selected.empty()) {
        return false;
    }
    std::vector<std::string> parts;
    Split(selected, '|', parts);
    return !parts.empty() && parts.back() == "Blend";
}

void WarnCanvasBlendOnce()
{
    static std::atomic<bool> warned{ false };
    if (!warned.exchange(true)) {
        auto logger = spdlog::get("render");
        if (logger) {
            logger->warn(
                "Effect Block: Canvas Mode with LayersSelected \"Blend\" is unsupported inside a block (requires finalized sequence output). That layer is skipped for canvas preload.");
        }
    }
}

void ApplyColorMask(Effect* ef, PixelBufferClass& buffer)
{
    if (ef == nullptr) {
        return;
    }
    xlColor colorMask = xlColor::NilColor();
    const Model* m = buffer.GetModel();
    if (m != nullptr) {
        if (m->GetStringType().compare(0, 12, "Single Color") == 0 || m->GetStringType() == "Node Single Color") {
            colorMask = buffer.GetNodeMaskColor(0);
            if (colorMask == xlBLACK) {
                colorMask = xlColor::NilColor();
            }
        }
    }
    ef->SetColorMask(colorMask);
}

bool RenderChildEffect(Effect* ef, int layer, int frame, SettingsMap& settingsMap, PixelBufferClass& nested)
{
    if (ef == nullptr || ef->GetEffectIndex() < 0) {
        return false;
    }
    if (nested.IsRenderingDisabled(layer)) {
        return false;
    }
    RenderBuffer& rb = nested.BufferForLayer(layer, -1);
    if (rb.BufferHt == 0 || rb.BufferWi == 0) {
        return false;
    }

    RenderContext* ctx = nested.GetRenderContext();
    if (ctx == nullptr) {
        return false;
    }

    if (ef->GetEffectIndex() == EffectManager::eff_EFFECTBLOCK) {
        static std::atomic<bool> nestedWarned{ false };
        if (!nestedWarned.exchange(true)) {
            auto logger = spdlog::get("render");
            if (logger) {
                logger->warn("Effect Block: nested Effect Blocks are not supported in Phase 1; inner block layers are cleared.");
            }
        }
        rb.Clear();
        return false;
    }

    ApplyColorMask(ef, nested);
    bool resetState = true;
    nested.SetLayer(layer, frame, resetState);

    RenderableEffect* reff = ctx->GetEffectManager().GetEffect(ef->GetEffectIndex());
    if (reff == nullptr) {
        return false;
    }

    // No RenderCache / GetFrame / AddFrame for block-internal renders (DESIGN_LOCK.md).
    reff->Render(ef, settingsMap, rb);
    GPURenderUtils::waitForRenderCompletion(&rb);
    nested.HandleLayerBlurZoom(frame, layer);
    nested.HandleLayerTransitions(frame, layer);
    return true;
}

void PreloadCanvasLayer(int layer, int frame, PixelBufferClass& nested, std::vector<bool>& validLayers)
{
    if (!nested.IsCanvasMix(layer) || layer >= nested.GetLayerCount() - 1) {
        return;
    }
    if (nested.IsRenderingDisabled(layer)) {
        return;
    }

    std::vector<bool> vl = validLayers;
    for (int i = layer + 1; i < (int)vl.size(); ++i) {
        if (vl[i]) {
            // default canvas: all valid layers below (higher index) in this nested stack only
        }
    }

    RenderBuffer& rb = nested.BufferForLayer(layer, -1);
    nested.CalcOutput(frame, vl, layer, true);

    std::vector<uint8_t> done(rb.GetPixelCount());
    for (const auto& n : rb.GetNodes()) {
        for (const auto& a : n->Coords) {
            const int x = a.bufX;
            const int y = a.bufY;
            if (x >= 0 && x < rb.BufferWi && y >= 0 && y < rb.BufferHt) {
                done[size_t(y) * size_t(rb.BufferWi) + size_t(x)] = 1;
            }
        }
    }
    nested.PrepareMixedColorParams(vl, frame);
    parallel_for(0, rb.BufferHt, [&rb, &nested, &done, &vl, frame](int y) {
        xlColor c;
        for (int x = 0; x < rb.BufferWi; ++x) {
            if (!done[size_t(y) * size_t(rb.BufferWi) + size_t(x)]) {
                nested.GetMixedColor(x, y, c, vl, frame);
                rb.SetPixel(x, y, c);
            }
        }
    }, 500);
}

void CopyCompositedPixels(PixelBufferClass& nested, const std::vector<bool>& validLayers, int frame, RenderBuffer& output)
{
    RenderBuffer& src = nested.BufferForLayer(0, -1);
    if (src.BufferWi != output.BufferWi || src.BufferHt != output.BufferHt || src.GetPixelCount() != output.GetPixelCount()) {
        nested.PrepareMixedColorParams(validLayers, frame);
        parallel_for(0, output.BufferHt, [&nested, &output, &validLayers, frame](int y) {
            xlColor c;
            for (int x = 0; x < output.BufferWi; ++x) {
                nested.GetMixedColor(x, y, c, validLayers, frame);
                output.SetPixel(x, y, c);
            }
        }, 500);
        return;
    }
    std::memcpy(output.GetPixels(), src.GetPixels(), size_t(src.GetPixelCount()) * sizeof(xlColor));
}

} // namespace

EffectBlock& EffectBlock::Registry()
{
    static EffectBlock instance;
    return instance;
}

EffectBlock::EffectBlock() = default;
EffectBlock::~EffectBlock() = default;

std::vector<std::unique_ptr<EffectLayer>>& EffectBlock::ChildLayers(Effect* hostEffect)
{
    static std::vector<std::unique_ptr<EffectLayer>> orphan;
    if (hostEffect == nullptr) {
        orphan.clear();
        return orphan;
    }
    return _childLayersByHost[hostEffect];
}

const std::vector<std::unique_ptr<EffectLayer>>& EffectBlock::ChildLayers(Effect* hostEffect) const
{
    static const std::vector<std::unique_ptr<EffectLayer>> empty;
    if (hostEffect == nullptr) {
        return empty;
    }
    auto it = _childLayersByHost.find(hostEffect);
    if (it == _childLayersByHost.end()) {
        return empty;
    }
    return it->second;
}

void EffectBlock::Erase(Effect* hostEffect)
{
    if (hostEffect == nullptr) {
        return;
    }
    _childLayersByHost.erase(hostEffect);
}

void EffectBlock::RenderIntoBuffer(Effect* hostEffect, RenderBuffer& output)
{
    if (hostEffect == nullptr) {
        output.Clear();
        return;
    }

    RenderContext* ctx = output.renderContext;
    const Model* model = output.GetModel();
    if (ctx == nullptr || model == nullptr) {
        output.Clear();
        return;
    }

    const auto& childLayerStorage = ChildLayers(hostEffect);
    const int numChildLayers = std::min(int(childLayerStorage.size()), kMaxChildLayers);
    if (numChildLayers <= 0) {
        output.Clear();
        return;
    }

    const int frame = output.curPeriod;
    const int frameTimeMs = output.frameTimeInMs;

    PixelBufferClass nested(ctx);
    nested.InitBuffer(*model, numChildLayers, frameTimeMs);

    // Match RenderEngine: default-construct then assign (never Type(name) form).
    std::vector<bool> validLayers;
    std::vector<SettingsMap> blockSettingsMaps;
    std::vector<int> lastEffectIdx;
    validLayers.assign(static_cast<size_t>(numChildLayers), false);
    blockSettingsMaps.assign(static_cast<size_t>(numChildLayers), SettingsMap());
    lastEffectIdx.assign(static_cast<size_t>(numChildLayers), 0);

    for (int layer = numChildLayers - 1; layer >= 0; --layer) {
        const size_t layerIdx = static_cast<size_t>(layer);
        EffectLayer* elayer = childLayerStorage[layerIdx].get();
        if (elayer == nullptr) {
            continue;
        }

        Effect* ef = FindEffectForFrame(elayer, frame, frameTimeMs, lastEffectIdx[layerIdx]);

        InitializeLayer(layer, frame, ef, blockSettingsMaps[layerIdx], &nested);

        if (nested.IsVariableSubBuffer(layer)) {
            nested.PrepareVariableSubBuffer(frame, layer);
        }

        const bool persist = nested.IsPersistent(layer);
        bool freeze = false;
        if (ef != nullptr) {
            const int effectFrame = frame - (ef->GetStartTimeMS() / frameTimeMs);
            freeze = nested.GetFreezeFrame(layer) != 999999 && nested.GetFreezeFrame(layer) <= effectFrame;
        }

        if ((!persist && !freeze) || ef == nullptr || ef->GetEffectIndex() == -1) {
            nested.Clear(layer);
        }

        if (ef == nullptr || ef->GetEffectIndex() == -1) {
            continue;
        }

        if (nested.IsCanvasMix(layer) && layer < numChildLayers - 1 && !nested.IsRenderingDisabled(layer)) {
            if (LayerSelectedIncludesCanvasBlend(blockSettingsMaps[layerIdx])) {
                WarnCanvasBlendOnce();
            } else {
                PreloadCanvasLayer(layer, frame, nested, validLayers);
            }
        }

        validLayers[layerIdx] = RenderChildEffect(ef, layer, frame, blockSettingsMaps[layerIdx], nested);
    }

    for (int layer = numChildLayers - 1; layer >= 0; --layer) {
        const size_t layerIdx = static_cast<size_t>(layer);
        if (validLayers[layerIdx]) {
            GPURenderUtils::waitForRenderCompletion(&nested.BufferForLayer(layer, -1));
        }
    }

    nested.CalcOutput(frame, validLayers, 0, true);
    GPURenderUtils::waitForRenderCompletion(&nested.BufferForLayer(0, -1));
    CopyCompositedPixels(nested, validLayers, frame, output);
}
