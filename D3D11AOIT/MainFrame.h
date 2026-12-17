#pragma once
#include "framework.h"
#include "GltfService.h"
#include <DirectXMath.h>
#include <wx/ribbon/bar.h>
#include <wx/listctrl.h>
#include <wx/treectrl.h>

class wxRibbonButtonBarEvent;
class RenderService;

struct EntityInfo
{
    int parentId;
    wxString name;
    GUID renderEntityId;
    DirectX::XMFLOAT3 position;
    DirectX::XMFLOAT3 rotate;
    DirectX::XMFLOAT3 scale;
    wxColour color;
    float opacity;
};

struct Mesh
{
    Gltf gltf;
    std::map<std::wstring_view, GUID> meshGuidTable;
};

class MainFrame :
    public wxFrame
{
public:
    explicit MainFrame();

    ~MainFrame() override;

    bool Create(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize);

protected:
    void CentrePanelOnSized(wxSizeEvent&);

    void RenderTimerOnTick(wxTimerEvent&);

    void EntityListOnSelected(wxTreeEvent& event);

    void PropertyGridOnChanged(wxPropertyGridEvent& event);

    void PropertyGridOnChanging(wxPropertyGridEvent& event);

    void RibbonBarOnClickedNewEntity(wxRibbonButtonBarEvent& event);

    void OnCommandCube(wxCommandEvent&);

    void OnCommandSphere(wxCommandEvent&);

    void OnCommandCylinder(wxCommandEvent&);

    void AssetListViewOnItemActivated(wxListEvent& evt);

private:
    uintptr_t m_latestId;
    wxRibbonBar* m_pRibbonBar;
    wxPanel* m_auiPanel;
    wxAuiManager m_auiMgr;
    wxPanel* m_pEntityListPanel;
    wxTreeCtrl* m_pEntityHierarchy;
    wxPanel* m_pPropertyPanel;
    wxPropertyGridManager* m_pPropGridMgr;
    wxListCtrl* m_pAssetListView;
    wxControl* m_pCentrePanel;
    wxTimer* m_pRenderTimer;
    RenderService* m_pRenderService;
    std::unique_ptr<GltfService> m_gltfService;
    std::vector<EntityInfo> m_entityList;

    std::map<wxString, Gltf> m_table;
};
