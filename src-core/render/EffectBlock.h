#pragma once

/***************************************************************
 * Effect Blocks prototype — TimoVinkk/xLights fork (effect-blocks)
 **************************************************************/

#include <map>
#include <memory>
#include <vector>
class Effect;
class EffectLayer;
class RenderBuffer;

class EffectBlock
{
public:
    static constexpr int kMaxChildLayers = 8;

    EffectBlock();
    ~EffectBlock();

    EffectBlock(const EffectBlock&) = delete;
    EffectBlock& operator=(const EffectBlock&) = delete;

    void SetHostEffectId(int effectId);
    int GetHostEffectId() const { return _hostEffectId; }

    std::vector<std::unique_ptr<EffectLayer>>& ChildLayers(int hostEffectId);
    const std::vector<std::unique_ptr<EffectLayer>>& ChildLayers(int hostEffectId) const;

    // Composites child layers into host RenderBuffer for the current frame (Phase 1 mini-pipeline).
    void RenderIntoBuffer(Effect* hostEffect, RenderBuffer& output);

    static EffectBlock& Registry();

private:
    int _hostEffectId = -1;
    std::map<int, std::vector<std::unique_ptr<EffectLayer>>> _childLayersByHostId;
};
