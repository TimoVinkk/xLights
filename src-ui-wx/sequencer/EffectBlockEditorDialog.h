#pragma once

/***************************************************************
 * Effect Blocks prototype — TimoVinkk/xLights fork (effect-blocks)
 **************************************************************/

#include <wx/dialog.h>

class Effect;
class EffectLayer;
class EffectManager;
class wxButton;
class wxListBox;

class EffectBlockEditorDialog : public wxDialog
{
public:
    EffectBlockEditorDialog(wxWindow* parent, Effect* hostEffect, EffectManager& effectManager);
    ~EffectBlockEditorDialog() override;

private:
    void BuildUi();
    void RefreshLayerList();
    void RefreshEffectList();
    EffectLayer* SelectedChildLayer() const;
    int SelectedLayerIndex() const;

    void OnAddLayer(wxCommandEvent& event);
    void OnRemoveLayer(wxCommandEvent& event);
    void OnAddPlaceholderEffect(wxCommandEvent& event);
    void OnRemoveEffect(wxCommandEvent& event);
    void OnLayerSelection(wxCommandEvent& event);
    void OnEffectSelection(wxCommandEvent& event);

    Effect* _hostEffect = nullptr;
    EffectManager& _effectManager;

    wxListBox* _layerList = nullptr;
    wxListBox* _effectList = nullptr;
    wxButton* _btnRemoveLayer = nullptr;
    wxButton* _btnAddEffect = nullptr;
    wxButton* _btnRemoveEffect = nullptr;

    static const long ID_LAYER_LIST;
    static const long ID_EFFECT_LIST;
    static const long ID_BTN_ADD_LAYER;
    static const long ID_BTN_REMOVE_LAYER;
    static const long ID_BTN_ADD_EFFECT;
    static const long ID_BTN_REMOVE_EFFECT;

    wxDECLARE_EVENT_TABLE();
};
