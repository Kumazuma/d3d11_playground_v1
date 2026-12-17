#include "framework.h"
#include "MainFrame.h"
#include <wx/propgrid/manager.h>
#include <wx/propgrid/advprops.h>
#include <wx/ribbon/art.h>
#include <wx/ribbon/buttonbar.h>
#include "RenderService.h"
#include "GltfVfsFileDirectory.h"

namespace ID
{
    enum 
    {
        RenderTimer = wxID_HIGHEST + 1,
        AssetBrowser,
        CommandNewEntity,
        CommandAddCube,
        CommandAddSphere,
        CommandAddCylinder
    };

}

namespace 
{

    class IntegerTreeItemData : public wxTreeItemData
    {
    public:
        IntegerTreeItemData(int value)
            : wxTreeItemData()
            , m_value(value)
        {

        }

        int m_value;
    };
}

MainFrame::MainFrame()
    : m_pPropertyPanel(nullptr)
    , m_pPropGridMgr(nullptr)
    , m_pCentrePanel(nullptr)
    , m_pRenderTimer(nullptr)
    , m_pRibbonBar(nullptr)
    , m_pEntityListPanel(nullptr)
    , m_pEntityHierarchy(nullptr)
    , m_pRenderService(nullptr)
    , m_latestId(0)
    , m_gltfService{}
{
    auto cwd = wxGetCwd().ToStdWstring();
    std::filesystem::path ps = cwd;
    ps = ps / L"Assets";
    auto vfs = std::make_shared< GltfVfsFileDirectory >(ps.wstring());
    m_gltfService = std::make_unique<GltfService>(std::move(vfs));
}

MainFrame::~MainFrame()
{
    if (m_pRenderService != nullptr)
    {
        delete m_pRenderService;
        m_pRenderService = nullptr;
    }

    if (m_pRenderTimer != nullptr)
    {
        delete m_pRenderTimer;
        m_pRenderTimer = nullptr;
    }
}

bool MainFrame::Create(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos, const wxSize& size)
{
    if (!wxFrame::Create(parent, id, title, pos, size))
        return false;

    m_auiPanel = new(std::nothrow) wxPanel{ this, wxID_ANY };
    if (m_auiPanel == nullptr)
        return false;

    m_pRibbonBar = new(std::nothrow) wxRibbonBar{ this, wxID_ANY };
    if (m_pRibbonBar == nullptr)
        return false;

    m_pRibbonBar->SetArtProvider(new wxRibbonMSWFlatArtProvider{});
    auto pHomePage = new wxRibbonPage(m_pRibbonBar, wxID_ANY, wxS("Home"));
    auto pCommandPanel = new wxRibbonPanel(pHomePage, wxID_ANY, wxS("Commands"));
    auto pCommandButtonBar = new wxRibbonButtonBar(pCommandPanel, wxID_ANY);
    pCommandButtonBar->AddDropdownButton(ID::CommandNewEntity, wxS("New Entity"), wxArtProvider::GetBitmapBundle(wxART_PLUS, wxART_BUTTON));
    m_pRibbonBar->Realize();
    auto mainSizer = new(std::nothrow) wxBoxSizer{ wxVERTICAL };
    mainSizer->Add(m_pRibbonBar, 0, wxEXPAND);
    mainSizer->Add(m_auiPanel, 1, wxEXPAND);
    SetSizer(mainSizer);

    m_pPropertyPanel = new(std::nothrow) wxPanel{ m_auiPanel, wxID_ANY };
    if (m_pPropertyPanel == nullptr)
        return false;

    auto propGridStyle = wxPGMAN_DEFAULT_STYLE | wxPG_BOLD_MODIFIED | wxPG_TOOLTIPS | wxPG_DESCRIPTION;
    m_pPropertyPanel->SetDoubleBuffered(true);
    m_pPropGridMgr = new(std::nothrow) wxPropertyGridManager{ m_pPropertyPanel, wxID_ANY, wxDefaultPosition, wxDefaultSize, propGridStyle };
    if (m_pPropGridMgr == nullptr)
        return false;

    m_pPropGridMgr->SetExtraStyle(wxPG_EX_NATIVE_DOUBLE_BUFFERING);
    auto pPropPage = m_pPropGridMgr->AddPage("Properties");
    pPropPage->Append(new wxStringProperty{ wxS("Name"), wxS("name") });
    pPropPage->Append(new wxPropertyCategory{ wxS("Position"), wxS("position") });
    pPropPage->Append(new wxFloatProperty{ wxS("X"), wxS("position_x") });
    pPropPage->Append(new wxFloatProperty{ wxS("Y"), wxS("position_y") });
    pPropPage->Append(new wxFloatProperty{ wxS("Z"), wxS("position_z") });
    pPropPage->Append(new wxPropertyCategory{ wxS("Rotation"), wxS("rotate") });
    pPropPage->Append(new wxFloatProperty{ wxS("X"), wxS("rotate_x") });
    pPropPage->Append(new wxFloatProperty{ wxS("Y"), wxS("rotate_y") });
    pPropPage->Append(new wxFloatProperty{ wxS("Z"), wxS("rotate_z") });
    pPropPage->Append(new wxPropertyCategory{ wxS("Scale"), wxS("scale") });
    pPropPage->Append(new wxFloatProperty{ wxS("X"), wxS("scale_x") });
    pPropPage->Append(new wxFloatProperty{ wxS("Y"), wxS("scale_y") });
    pPropPage->Append(new wxFloatProperty{ wxS("Z"), wxS("scale_z") });
    pPropPage->Append(new wxPropertyCategory{wxS("Appearance")});
    pPropPage->Append(new wxColourProperty{ wxS("Color"), wxS("color") });
    pPropPage->Append(new wxFloatProperty{ wxS("Opacity"), wxS("opacity") });

    auto pSizer = new(std::nothrow) wxBoxSizer{ wxVERTICAL };
    if (pSizer == nullptr)
        return false;

    pSizer->Add(m_pPropGridMgr, 1, wxEXPAND);
    m_pPropertyPanel->SetSizer(pSizer);

    m_pEntityListPanel = new(std::nothrow) wxPanel{ m_auiPanel, wxID_ANY };
    if (m_pEntityListPanel == nullptr)
        return false;

    m_pEntityHierarchy = new(std::nothrow) wxTreeCtrl{ m_pEntityListPanel, wxID_ANY };
    if (m_pEntityHierarchy == nullptr)
        return false;

    m_pAssetListView = new(std::nothrow) wxListCtrl{ m_auiPanel, ID::AssetBrowser , wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxBORDER_THEME };
    if (m_pAssetListView == nullptr)
        return false;

    pSizer = new(std::nothrow) wxBoxSizer{ wxVERTICAL };
    pSizer->Add(m_pEntityHierarchy, 1, wxEXPAND);
    m_pEntityListPanel->SetSizer(pSizer);

    m_pCentrePanel = new(std::nothrow) wxControl{};
    if (m_pCentrePanel == nullptr)
        return false;

    m_pCentrePanel->Create(m_auiPanel, wxID_ANY);
    m_auiMgr.SetFlags(wxAUI_MGR_DEFAULT | wxAUI_MGR_RECTANGLE_HINT);
    m_auiMgr.SetManagedWindow(m_auiPanel);
    m_auiMgr.AllowDocksForMinPanes(wxLEFT | wxRIGHT);
    // Give this pane an icon, too, just for testing.
    int iconSize = m_auiMgr.GetArtProvider()->GetMetricForWindow(wxAUI_DOCKART_CAPTION_SIZE, this);

    // Make it even to use 16 pixel icons with default 17 caption height.
    iconSize &= ~1;

    auto propPaneInfo = 
        wxAuiPaneInfo()
        .Left()
        .Caption(wxS("Property Panel"))
        .CloseButton(false)
        .PinButton(true)
        .MinimizeButton(true)
        .Floatable(false)
        .Icon(wxArtProvider::GetBitmapBundle(wxART_EDIT, wxART_OTHER, wxSize{ iconSize, iconSize }));

    m_auiMgr.AddPane(m_pPropertyPanel, propPaneInfo);

    auto entityPaneInfo =
        wxAuiPaneInfo()
        .Right()
        .Caption(wxS("Entity List"))
        .CloseButton(false)
        .PinButton(true)
        .MinimizeButton(true)
        .Floatable(true)
        .Dockable(true)
        .Icon(wxArtProvider::GetBitmapBundle(wxART_LIST_VIEW, wxART_OTHER, wxSize{ iconSize, iconSize }));

    m_auiMgr.AddPane(m_pEntityListPanel, entityPaneInfo);

    auto assetPaneInfo =
        wxAuiPaneInfo()
        .Bottom()
        .Caption(wxS("Assets"))
        .CloseButton(false)
        .PinButton(true)
        .MinimizeButton(true)
        .Floatable(true)
        .Dockable(true)
        .Icon(wxArtProvider::GetBitmapBundle(wxART_FOLDER, wxART_OTHER, wxSize{ iconSize, iconSize }));

    m_auiMgr.AddPane(m_pAssetListView, assetPaneInfo);


    m_auiMgr.AddPane(m_pCentrePanel, wxAuiPaneInfo().Center().Caption(wxS("Centre Panel")).CaptionVisible(false));
    m_auiMgr.Update();
    
    Layout();

    m_pRenderService = new(std::nothrow) RenderService{ m_pCentrePanel };

    m_pCentrePanel->Bind(wxEVT_SIZE, &MainFrame::CentrePanelOnSized, this);
    m_pRenderTimer = new(std::nothrow) wxTimer{ this, ID::RenderTimer };
    m_pRenderTimer->Start(1000/60);
    Bind(wxEVT_TIMER, &MainFrame::RenderTimerOnTick, this, ID::RenderTimer);
    
    auto rootItem = m_pEntityHierarchy->AddRoot(wxS("<World>"));
    
    auto cameraItemId = m_pEntityHierarchy->AppendItem(rootItem, wxS("<Camera>"));
    m_pEntityHierarchy->SetItemData(cameraItemId, new IntegerTreeItemData{ -1 });
    wxCommandEvent dummyEvent;
    OnCommandCube(dummyEvent);

    m_pEntityHierarchy->Bind(wxEVT_TREE_SEL_CHANGED, &MainFrame::EntityListOnSelected, this);
    m_pPropGridMgr->Bind(wxEVT_PG_CHANGED, &MainFrame::PropertyGridOnChanged, this);
    m_pPropGridMgr->Bind(wxEVT_PG_CHANGING, &MainFrame::PropertyGridOnChanging, this);
    Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &MainFrame::RibbonBarOnClickedNewEntity, this, ID::CommandNewEntity);


    auto cwd = wxGetCwd().ToStdWstring();
    std::filesystem::path ps = cwd;
    ps = ps / L"Assets";

    m_pAssetListView->AppendColumn(wxS("Name"));
    m_pAssetListView->AppendColumn(wxS("Type"));
    m_pAssetListView->AppendColumn(wxS("Size"));
    for (const auto& entry : std::filesystem::directory_iterator(ps))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }

        auto entryPath = entry.path();
        auto fileName = entryPath.filename().wstring();
        if (entryPath.extension() != L".glb")
        {
            continue;
        }

        auto s = m_gltfService->LoadGlb(fileName);
        if (!s.has_value())
        {
            continue;
        }

        m_table.emplace(fileName, std::move(*s));
        auto idx = m_pAssetListView->InsertItem(m_pAssetListView->GetItemCount(), fileName);
        
        m_pAssetListView->SetItem(idx, 2, wxString() << entry.file_size());
        m_pAssetListView->SetItem(idx, 1, wxS("Mesh"));
    }

    return true;
}

void MainFrame::CentrePanelOnSized(wxSizeEvent& event)
{
    m_pRenderService->ResizeTarget(event.GetSize());
}

void MainFrame::RenderTimerOnTick(wxTimerEvent&)
{
    m_pRenderService->Render();
}

void MainFrame::EntityListOnSelected(wxTreeEvent& event)
{
    auto itemId = event.GetItem();
    if (!itemId.IsOk())
    {
        return;
    }

    auto itemData = static_cast<IntegerTreeItemData*>(m_pEntityHierarchy->GetItemData(itemId));
    if (itemData == nullptr)
    {
        return;
    }

    // Handle the selected entity
    int index = itemData->m_value;
    if (index == -1)
    {
        // Camera selected
        DirectX::XMFLOAT3 position, rotate;
        m_pRenderService->GetCamera(position, rotate);
        m_pPropGridMgr->SetPropertyValue(wxS("name"), wxS("<Camera>"));
        m_pPropGridMgr->SetPropertyValue(wxS("position_x"), position.x);
        m_pPropGridMgr->SetPropertyValue(wxS("position_y"), position.y);
        m_pPropGridMgr->SetPropertyValue(wxS("position_z"), position.z);
        m_pPropGridMgr->SetPropertyValue(wxS("rotate_x"), rotate.x * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue(wxS("rotate_y"), rotate.y * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue(wxS("rotate_z"), rotate.z * 180.f / DirectX::XM_PI);
    }
    else
    {
        // Entity selected
        auto& entity = m_entityList.at(index);
        m_pPropGridMgr->SetPropertyValue(wxS("name"), entity.name);
        m_pPropGridMgr->SetPropertyValue(wxS("position_x"), entity.position.x);
        m_pPropGridMgr->SetPropertyValue(wxS("position_y"), entity.position.y);
        m_pPropGridMgr->SetPropertyValue(wxS("position_z"), entity.position.z);
        m_pPropGridMgr->SetPropertyValue(wxS("rotate_x"), entity.rotate.x * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue(wxS("rotate_y"), entity.rotate.y * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue(wxS("rotate_z"), entity.rotate.z * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue(wxS("scale_x"), entity.scale.x);
        m_pPropGridMgr->SetPropertyValue(wxS("scale_y"), entity.scale.y);
        m_pPropGridMgr->SetPropertyValue(wxS("scale_z"), entity.scale.z);
        m_pPropGridMgr->SetPropertyValue(wxS("color"), entity.color);
        m_pPropGridMgr->SetPropertyValue(wxS("opacity"), entity.opacity);
    }
}

void MainFrame::PropertyGridOnChanged(wxPropertyGridEvent& event)
{
    auto itemId = m_pEntityHierarchy->GetSelection();
    if (!itemId.IsOk())
        return;

    auto itemData = static_cast<IntegerTreeItemData*>(m_pEntityHierarchy->GetItemData(itemId));
    if (itemData == nullptr)
        return;

    auto index = itemData->m_value;
    auto propertyName = event.GetPropertyName();

    static const std::unordered_map<wxString, float DirectX::XMFLOAT3::*> propertyToVectorComponent = {
        { wxS("position_x"), &DirectX::XMFLOAT3::x },
        { wxS("position_y"), &DirectX::XMFLOAT3::y },
        { wxS("position_z"), &DirectX::XMFLOAT3::z },
        { wxS("rotate_x"), &DirectX::XMFLOAT3::x },
        { wxS("rotate_y"), &DirectX::XMFLOAT3::y },
        { wxS("rotate_z"), &DirectX::XMFLOAT3::z },
        { wxS("scale_x"), &DirectX::XMFLOAT3::x },
        { wxS("scale_y"), &DirectX::XMFLOAT3::y },
        { wxS("scale_z"), &DirectX::XMFLOAT3::z }
    };

    if (index == -1)
    {
        // Camera property changed
        DirectX::XMFLOAT3 position, rotate;
        m_pRenderService->GetCamera(position, rotate);

        float DirectX::XMFLOAT3::* const field = propertyToVectorComponent.at(propertyName);
        DirectX::XMFLOAT3* target = nullptr;
        float valocity = 1.f;
        if (propertyName == wxS("position_x") || propertyName == wxS("position_y") || propertyName == wxS("position_z"))
        {
            target = &position;
        }
        else if (propertyName == wxS("rotate_x") || propertyName == wxS("rotate_y") || propertyName == wxS("rotate_z"))
        {
            target = &rotate;
            valocity = DirectX::XM_PI / 180.f; // Convert radians to degrees for rotation
        }

        target->*field = event.GetPropertyValue().GetDouble() * valocity;
        m_pRenderService->SetCamera(position, rotate);
    }
    else
    {
        auto& item = m_entityList.at(index);
        if (propertyName == wxS("name"))
        {
            // Handle name change
            item.name = event.GetPropertyValue().GetString();
            m_pEntityHierarchy->SetItemText(itemId, item.name);
        }
        else
        {
            auto itFieldTable = propertyToVectorComponent.find(propertyName);
            if (itFieldTable != propertyToVectorComponent.end())
            {
                float DirectX::XMFLOAT3::* const field = itFieldTable->second;
                DirectX::XMFLOAT3* target = nullptr;
                float valocity = 1.f;
                if (propertyName == wxS("position_x") || propertyName == wxS("position_y") || propertyName == wxS("position_z"))
                {
                    target = &item.position;
                }
                else if (propertyName == wxS("rotate_x") || propertyName == wxS("rotate_y") || propertyName == wxS("rotate_z"))
                {
                    target = &item.rotate;
                    valocity = DirectX::XM_PI / 180.f; // Convert radians to degrees for rotation
                }
                else if (propertyName == wxS("scale_x") || propertyName == wxS("scale_y") || propertyName == wxS("scale_z"))
                {
                    target = &item.scale;
                }

                target->*field = event.GetPropertyValue().GetDouble() * valocity;

                m_pRenderService->SetObjectPosition(item.renderEntityId, item.position);
                m_pRenderService->SetObjectRotate(item.renderEntityId, item.rotate);
                m_pRenderService->SetObjectScale(item.renderEntityId, item.scale);
            }
            else if (propertyName == wxS("color"))
            {
                item.color << event.GetPropertyValue();
                m_pRenderService->SetObjectColor(item.renderEntityId, DirectX::XMFLOAT3{ item.color.Red() / 255.f, item.color.Green() / 255.f, item.color.Blue() / 255.f });
            }
            else if (propertyName == wxS("opacity"))
            {
                item.opacity = event.GetPropertyValue().GetDouble();
                m_pRenderService->SetObjectOpacity(item.renderEntityId, item.opacity);
            }
        }
    }
}

void MainFrame::PropertyGridOnChanging(wxPropertyGridEvent& event)
{

    auto itemId = m_pEntityHierarchy->GetSelection();
    if (!itemId.IsOk())
    {
        event.Veto();
        return;
    }

    auto itemData = static_cast<IntegerTreeItemData*>(m_pEntityHierarchy->GetItemData(itemId));
    if (itemData == nullptr)
    {
        event.Veto();
        return;
    }

    auto index = itemData->m_value;
    auto propertyName = event.GetPropertyName();
    if (index != -1)
        return;
    

    // Camera property changing
    if (propertyName == wxS("position_x") || propertyName == wxS("position_y") || propertyName == wxS("position_z"))
    {
        return;
    }

    if (propertyName == wxS("rotate_x") || propertyName == wxS("rotate_y") || propertyName == wxS("rotate_z"))
    {
        return;
    }

    event.Veto();
}

void MainFrame::RibbonBarOnClickedNewEntity(wxRibbonButtonBarEvent& event)
{
    wxMenu menu;
    menu.Append(ID::CommandAddCube, wxS("Add Cube"));
    menu.Append(ID::CommandAddSphere, wxS("Add Sphere"));
    menu.Append(ID::CommandAddCylinder, wxS("Add Cylinder"));
    menu.Bind(wxEVT_MENU, &MainFrame::OnCommandCube, this, ID::CommandAddCube);
    menu.Bind(wxEVT_MENU, &MainFrame::OnCommandSphere, this, ID::CommandAddSphere);
    menu.Bind(wxEVT_MENU, &MainFrame::OnCommandCylinder, this, ID::CommandAddCylinder);
    PopupMenu(&menu);
}

void MainFrame::OnCommandCube(wxCommandEvent&)
{
    auto id = m_pRenderService->AddObject(ObjectType::Cube);

    m_latestId += 1;
    wxString entityName = wxString::Format(wxS("Item %d"), (int)m_latestId);
    int index = m_entityList.size();
    m_entityList.push_back({ 0, entityName, id, DirectX::XMFLOAT3(0.f, 0.f, 0.f), DirectX::XMFLOAT3(0.f, 0.f, 0.f), DirectX::XMFLOAT3(1.f, 1.f, 1.f), wxColour(255, 255, 255), 1.f});
    auto itemId = m_pEntityHierarchy->AppendItem(m_pEntityHierarchy->GetRootItem(), entityName);
    m_pEntityHierarchy->SetItemData(itemId, new IntegerTreeItemData{ index });
}

void MainFrame::OnCommandSphere(wxCommandEvent&)
{
    auto id = m_pRenderService->AddObject(ObjectType::Sphere);

    m_latestId += 1;
    wxString entityName = wxString::Format(wxS("Item %d"), (int)m_latestId);
    int index = m_entityList.size();
    m_entityList.push_back({ 0, entityName, id, DirectX::XMFLOAT3(0.f, 0.f, 0.f), DirectX::XMFLOAT3(0.f, 0.f, 0.f), DirectX::XMFLOAT3(1.f, 1.f, 1.f), wxColour(255, 255, 255), 1.f });
    auto itemId = m_pEntityHierarchy->AppendItem(m_pEntityHierarchy->GetRootItem(), entityName);
    m_pEntityHierarchy->SetItemData(itemId, new IntegerTreeItemData{ index });
}

void MainFrame::OnCommandCylinder(wxCommandEvent&)
{
    auto id = m_pRenderService->AddObject(ObjectType::Cylinder);

    m_latestId += 1;
    wxString entityName = wxString::Format(wxS("Item %d"), (int)m_latestId);
    int index = m_entityList.size();
    m_entityList.push_back({ 0, entityName, id, DirectX::XMFLOAT3(0.f, 0.f, 0.f), DirectX::XMFLOAT3(0.f, 0.f, 0.f), DirectX::XMFLOAT3(1.f, 1.f, 1.f), wxColour(255, 255, 255), 1.f });
    auto itemId = m_pEntityHierarchy->AppendItem(m_pEntityHierarchy->GetRootItem(), entityName);
    m_pEntityHierarchy->SetItemData(itemId, new IntegerTreeItemData{ index });
}

void MainFrame::AssetListViewOnItemActivated(wxListEvent& evt)
{
    int selection = evt.GetSelection();
    if (selection == wxNOT_FOUND)
    {
        return;
    }

    
}
