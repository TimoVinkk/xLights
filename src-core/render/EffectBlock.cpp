/***************************************************************
 * Effect Blocks prototype — TimoVinkk/xLights fork (effect-blocks)
 **************************************************************/

#include "EffectBlock.h"

#include "../effects/EffectManager.h"
#include "Effect.h"
#include "EffectLayer.h"
#include "RenderBuffer.h"

EffectBlock& EffectBlock::Registry()
{
    static EffectBlock instance;
    return instance;
}

EffectBlock::EffectBlock() = default;
EffectBlock::~EffectBlock() = default;

void EffectBlock::SetHostEffectId(int effectId)
{
    _hostEffectId = effectId;
}

std::vector<std::unique_ptr<EffectLayer>>& EffectBlock::ChildLayers(int hostEffectId)
{
    return _childLayersByHostId[hostEffectId];
}

const std::vector<std::unique_ptr<EffectLayer>>& EffectBlock::ChildLayers(int hostEffectId) const
{
    static const std::vector<std::unique_ptr<EffectLayer>> empty;
    auto it = _childLayersByHostId.find(hostEffectId);
    if (it == _childLayersByHostId.end()) {
        return empty;
    }
    return it->second;
}

void EffectBlock::RenderIntoBuffer(Effect* hostEffect, RenderBuffer& output)
{
    if (hostEffect == nullptr) {
        return;
    }
    const int id = hostEffect->GetID();
    (void)ChildLayers(id);
    // Phase 1 render agent: nested PixelBufferClass mini-pipeline (DESIGN_LOCK.md).
    output.Clear();
}
