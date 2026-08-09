/***************************************************************
 * Effect Blocks prototype — TimoVinkk/xLights fork (effect-blocks)
 **************************************************************/

#include "EffectBlockEditorDialog.h"

#include "effects/EffectManager.h"
#include "render/Effect.h"
#include "render/EffectBlock.h"
#include "render/EffectLayer.h"
#include "render/Element.h"

#include <memory>

#include <wx/button.h>
#include <wx/event.h>
#include <wx/intl.h>
#include <wx/listbox.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

const long EffectBlockEditorDialog::ID_LAYER_LIST = wxNewId();
const long EffectBlockEditorDialog::ID_EFFECT_LIST = wxNewId();
const long EffectBlockEditorDialog::ID_BTN_ADD_LAYER = wxNewId();
const long EffectBlockEditorDialog::ID_BTN_REMOVE_LAYER = wxNewId();
const long EffectBlockEditorDialog::ID_BTN_ADD_EFFECT = wxNewId();
const long EffectBlockEditorDialog::ID_BTN_REMOVE_EFFECT = wxNewId();

wxBEGIN_EVENT_TABLE(EffectBlockEditorDialog, wxDialog)
    EVT_BUTTON(ID_BTN_ADD_LAYER, EffectBlockEditorDialog::OnAddLayer)
    EVT_BUTTON(ID_BTN_REMOVE_LAYER, EffectBlockEditorDialog::OnRemoveLayer)
    EVT_BUTTON(ID_BTN_ADD_EFFECT, EffectBlockEditorDialog::OnAddPlaceholderEffect)
    EVT_BUTTON(ID_BTN_REMOVE_EFFECT, EffectBlockEditorDialog::OnRemoveEffect)
    EVT_LISTBOX(ID_LAYER_LIST, EffectBlockEditorDialog::OnLayerSelection)
    EVT_LISTBOX(ID_EFFECT_LIST, EffectBlockEditorDialog::OnEffectSelection)
wxEND_EVENT_TABLE()

EffectBlockEditorDialog::EffectBlockEditorDialog(wxWindow* parent, Effect* hostEffect, EffectManager& effectManager)
    : wxDialog(parent, wxID_ANY, _("Effect Block (experimental)"), wxDefaultPosition, wxSize(480, 360),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
    , _hostEffect(hostEffect)
    , _effectManager(effectManager)
{
    BuildUi();
    RefreshLayerList();
    RefreshEffectList();
    SetEscapeId(wxID_CANCEL);
}

EffectBlockEditorDialog::~EffectBlockEditorDialog() = default;

void EffectBlockEditorDialog::BuildUi()
{
    auto* root = new wxBoxSizer(wxVERTICAL);

    root->Add(new wxStaticText(this, wxID_ANY,
                               _("Child layers are private to this block (max 8) — they do not appear on the timeline.\n"
                                 "1) Add layer  2) Add placeholder (white On)  3) OK, then scrub/play to render.\n"
                                 "Empty block output is black; that is expected until placeholders exist.")),
              0, wxALL | wxEXPAND, 8);

    auto* listsRow = new wxBoxSizer(wxHORIZONTAL);

    auto* layerCol = new wxBoxSizer(wxVERTICAL);
    layerCol->Add(new wxStaticText(this, wxID_ANY, _("Child layers")), 0, wxBOTTOM, 4);
    _layerList = new wxListBox(this, ID_LAYER_LIST, wxDefaultPosition, wxSize(160, 200), 0, nullptr, wxLB_SINGLE);
    layerCol->Add(_layerList, 1, wxEXPAND);
    auto* layerBtns = new wxBoxSizer(wxHORIZONTAL);
    layerBtns->Add(new wxButton(this, ID_BTN_ADD_LAYER, _("Add layer")), 0, wxRIGHT, 4);
    _btnRemoveLayer = new wxButton(this, ID_BTN_REMOVE_LAYER, _("Remove layer"));
    layerBtns->Add(_btnRemoveLayer, 0);
    layerCol->Add(layerBtns, 0, wxTOP, 6);
    listsRow->Add(layerCol, 1, wxEXPAND | wxRIGHT, 8);

    auto* effectCol = new wxBoxSizer(wxVERTICAL);
    effectCol->Add(new wxStaticText(this, wxID_ANY, _("Effects on selected layer")), 0, wxBOTTOM, 4);
    _effectList = new wxListBox(this, ID_EFFECT_LIST, wxDefaultPosition, wxSize(-1, 200), 0, nullptr, wxLB_SINGLE);
    effectCol->Add(_effectList, 1, wxEXPAND);
    auto* effectBtns = new wxBoxSizer(wxHORIZONTAL);
    _btnAddEffect = new wxButton(this, ID_BTN_ADD_EFFECT, _("Add placeholder"));
    effectBtns->Add(_btnAddEffect, 0, wxRIGHT, 4);
    _btnRemoveEffect = new wxButton(this, ID_BTN_REMOVE_EFFECT, _("Remove effect"));
    effectBtns->Add(_btnRemoveEffect, 0);
    effectCol->Add(effectBtns, 0, wxTOP, 6);
    listsRow->Add(effectCol, 2, wxEXPAND);

    root->Add(listsRow, 1, wxLEFT | wxRIGHT | wxEXPAND, 8);

    auto* stdBtns = new wxStdDialogButtonSizer();
    stdBtns->AddButton(new wxButton(this, wxID_OK));
    stdBtns->Realize();
    root->Add(stdBtns, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 8);

    SetSizer(root);
    Layout();
    GetSizer()->SetSizeHints(this);
}

int EffectBlockEditorDialog::SelectedLayerIndex() const
{
    if (_layerList == nullptr) {
        return wxNOT_FOUND;
    }
    return _layerList->GetSelection();
}

EffectLayer* EffectBlockEditorDialog::SelectedChildLayer() const
{
    if (_hostEffect == nullptr) {
        return nullptr;
    }
    const int idx = SelectedLayerIndex();
    if (idx == wxNOT_FOUND) {
        return nullptr;
    }
    const auto& layers = EffectBlock::Registry().ChildLayers(_hostEffect->GetID());
    if (idx < 0 || idx >= static_cast<int>(layers.size())) {
        return nullptr;
    }
    return layers[static_cast<size_t>(idx)].get();
}

void EffectBlockEditorDialog::RefreshLayerList()
{
    if (_layerList == nullptr || _hostEffect == nullptr) {
        return;
    }
    const int prev = _layerList->GetSelection();
    _layerList->Clear();
    const auto& layers = EffectBlock::Registry().ChildLayers(_hostEffect->GetID());
    for (size_t i = 0; i < layers.size(); ++i) {
        const EffectLayer* layer = layers[i].get();
        const int count = layer != nullptr ? layer->GetEffectCount() : 0;
        _layerList->Append(wxString::Format(_("Layer %zu (%d effect(s))"), i + 1, count));
    }
    if (!_layerList->IsEmpty()) {
        if (prev >= 0 && prev < _layerList->GetCount()) {
            _layerList->SetSelection(prev);
        } else {
            _layerList->SetSelection(0);
        }
    }
    const bool hasLayer = SelectedLayerIndex() != wxNOT_FOUND;
    _btnRemoveLayer->Enable(hasLayer);
    _btnAddEffect->Enable(hasLayer);
}

void EffectBlockEditorDialog::RefreshEffectList()
{
    if (_effectList == nullptr) {
        return;
    }
    _effectList->Clear();
    EffectLayer* layer = SelectedChildLayer();
    if (layer == nullptr) {
        _btnRemoveEffect->Enable(false);
        return;
    }
    for (int i = 0; i < layer->GetEffectCount(); ++i) {
        Effect* eff = layer->GetEffect(i);
        if (eff == nullptr) {
            continue;
        }
        wxString label = wxString::Format("%s  (%d–%d ms)",
                                          eff->GetEffectName().c_str(),
                                          eff->GetStartTimeMS(),
                                          eff->GetEndTimeMS());
        _effectList->Append(label);
    }
    _btnRemoveEffect->Enable(_effectList->GetSelection() != wxNOT_FOUND && _effectList->GetCount() > 0);
}

void EffectBlockEditorDialog::OnLayerSelection(wxCommandEvent& event)
{
    (void)event;
    RefreshEffectList();
    const bool hasLayer = SelectedLayerIndex() != wxNOT_FOUND;
    _btnRemoveLayer->Enable(hasLayer);
    _btnAddEffect->Enable(hasLayer);
}

void EffectBlockEditorDialog::OnEffectSelection(wxCommandEvent& event)
{
    (void)event;
    if (_effectList != nullptr && _btnRemoveEffect != nullptr) {
        _btnRemoveEffect->Enable(_effectList->GetSelection() != wxNOT_FOUND);
    }
}

void EffectBlockEditorDialog::OnAddLayer(wxCommandEvent& event)
{
    (void)event;
    if (_hostEffect == nullptr) {
        return;
    }
    auto& layers = EffectBlock::Registry().ChildLayers(_hostEffect->GetID());
    if (static_cast<int>(layers.size()) >= EffectBlock::kMaxChildLayers) {
        wxMessageBox(wxString::Format(_("At most %d child layers are allowed in Phase 1."), EffectBlock::kMaxChildLayers),
                     _("Effect Block"), wxOK | wxICON_WARNING, this);
        return;
    }
    EffectLayer* parentLayer = _hostEffect->GetParentEffectLayer();
    Element* parentElement = parentLayer != nullptr ? parentLayer->GetParentElement() : nullptr;
    if (parentElement == nullptr) {
        wxMessageBox(_("Cannot determine parent model for child layers."), _("Effect Block"), wxOK | wxICON_ERROR, this);
        return;
    }
    layers.push_back(std::make_unique<EffectLayer>(parentElement));
    RefreshLayerList();
    _layerList->SetSelection(_layerList->GetCount() - 1);
    RefreshEffectList();
}

void EffectBlockEditorDialog::OnRemoveLayer(wxCommandEvent& event)
{
    (void)event;
    if (_hostEffect == nullptr) {
        return;
    }
    const int idx = SelectedLayerIndex();
    if (idx == wxNOT_FOUND) {
        return;
    }
    auto& layers = EffectBlock::Registry().ChildLayers(_hostEffect->GetID());
    if (idx < 0 || idx >= static_cast<int>(layers.size())) {
        return;
    }
    layers.erase(layers.begin() + idx);
    RefreshLayerList();
    RefreshEffectList();
}

void EffectBlockEditorDialog::OnAddPlaceholderEffect(wxCommandEvent& event)
{
    (void)event;
    EffectLayer* layer = SelectedChildLayer();
    if (layer == nullptr || _hostEffect == nullptr) {
        return;
    }
    const int startMs = _hostEffect->GetStartTimeMS();
    const int endMs = _hostEffect->GetEndTimeMS();
    const std::string name = _effectManager.GetEffectName(EffectManager::eff_ON);
    // Empty palette renders as black/"nothing" — match EffectsGrid CreateACEffect default.
    std::string palette = "C_BUTTON_Palette1=#FFFFFF,C_CHECKBOX_Palette1=1";
    const std::string hostPal = _hostEffect->GetPaletteAsString();
    if (!hostPal.empty()) {
        palette = hostPal;
    }
    layer->AddEffect(0, name, "", palette, startMs, endMs, EFFECT_NOT_SELECTED, false);
    RefreshLayerList();
    RefreshEffectList();
}

void EffectBlockEditorDialog::OnRemoveEffect(wxCommandEvent& event)
{
    (void)event;
    EffectLayer* layer = SelectedChildLayer();
    if (layer == nullptr || _effectList == nullptr) {
        return;
    }
    const int sel = _effectList->GetSelection();
    if (sel == wxNOT_FOUND) {
        return;
    }
    layer->RemoveEffect(sel);
    RefreshLayerList();
    RefreshEffectList();
}
