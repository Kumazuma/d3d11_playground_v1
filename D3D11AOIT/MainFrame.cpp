#include "framework.h"
#include "MainFrame.h"
#include <wx/propgrid/manager.h>
#include <wx/propgrid/advprops.h>

#include "AoitRenderService.h"

namespace ID
{
    enum 
    {
        RenderTimer = wxID_HIGHEST + 1
    };
}

MainFrame::MainFrame()
    : m_pPropertyPanel(nullptr)
    , m_pPropGridMgr(nullptr)
    , m_pCentrePanel(nullptr)
    , m_pRenderTimer(nullptr)
{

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

    m_pPropertyPanel = new(std::nothrow) wxPanel{};
    if (m_pPropertyPanel == nullptr)
        return false;

    m_pPropertyPanel->SetDoubleBuffered(true);
    m_pPropertyPanel->Create(this, wxID_ANY);

    m_pPropGridMgr = new(std::nothrow) wxPropertyGridManager{};
    if (m_pPropGridMgr == nullptr)
        return false;

    auto propGridStyle = wxPGMAN_DEFAULT_STYLE | wxPG_BOLD_MODIFIED | wxPG_TOOLTIPS | wxPG_DESCRIPTION;
    m_pPropGridMgr->Create(m_pPropertyPanel, wxID_ANY, wxDefaultPosition, wxDefaultSize, propGridStyle);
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

    m_pEntityListPanel = new(std::nothrow) wxPanel{};
    if (m_pEntityListPanel == nullptr)
        return false;

    if (!m_pEntityListPanel->Create(this, wxID_ANY))
        return false;

    m_pEntityList = new(std::nothrow) wxListBox{};
    if (m_pEntityList == nullptr)
        return false;

    if (!m_pEntityList->Create(m_pEntityListPanel, wxID_ANY))
        return false;

    pSizer = new(std::nothrow) wxBoxSizer{ wxVERTICAL };
    pSizer->Add(m_pEntityList, 1, wxEXPAND);
    m_pEntityListPanel->SetSizer(pSizer);

    m_pCentrePanel = new(std::nothrow) wxControl{};
    if (m_pCentrePanel == nullptr)
        return false;

    m_pCentrePanel->Create(this, wxID_ANY);
    m_auiMgr.SetFlags(wxAUI_MGR_DEFAULT | wxAUI_MGR_RECTANGLE_HINT);
    m_auiMgr.SetManagedWindow(this);
    m_auiMgr.AllowDocksForMinPanes(wxLEFT | wxRIGHT);
    // Give this pane an icon, too, just for testing.
    int iconSize = m_auiMgr.GetArtProvider()->GetMetricForWindow(wxAUI_DOCKART_CAPTION_SIZE, this);

    // Make it even to use 16 pixel icons with default 17 caption height.
    iconSize &= ~1;

    auto propPaneInfo = 
        wxAuiPaneInfo()
        .Left()
        .Caption("Property Panel")
        .CloseButton(false)
        .PinButton(true)
        .MinimizeButton(true)
        .Floatable(false)
        .Icon(wxArtProvider::GetIcon(wxART_EDIT, wxART_OTHER, wxSize{ iconSize, iconSize }));

    m_auiMgr.AddPane(m_pPropertyPanel, propPaneInfo);

    auto entityPaneInfo =
        wxAuiPaneInfo()
        .Right()
        .Caption("Entity List")
        .CloseButton(false)
        .PinButton(true)
        .MinimizeButton(true)
        .Floatable(true)
        .Dockable(true)
        .Icon(wxArtProvider::GetIcon(wxART_LIST_VIEW, wxART_OTHER, wxSize{ iconSize, iconSize }));

    m_auiMgr.AddPane(m_pEntityListPanel, entityPaneInfo);

    m_auiMgr.AddPane(m_pCentrePanel, wxAuiPaneInfo().Center().Caption("Centre Panel").CaptionVisible(false));
    m_auiMgr.Update();
    
    m_pRenderService = new(std::nothrow) AoitRenderService{ m_pCentrePanel };

    m_pCentrePanel->Bind(wxEVT_SIZE, &MainFrame::CentrePanelOnSized, this);
    m_pRenderTimer = new(std::nothrow) wxTimer{ this, ID::RenderTimer };
    m_pRenderTimer->Start(1000/30);
    Bind(wxEVT_TIMER, &MainFrame::RenderTimerOnTick, this, ID::RenderTimer);
    auto obj = m_pRenderService->AddObject(ObjectType::Cube);
    m_entityList.push_back({ wxS("Item 1"), obj, DirectX::XMFLOAT3(0.f, 0.f, 0.f), DirectX::XMFLOAT3(0.f, 0.f, 0.f), DirectX::XMFLOAT3(1.f, 1.f, 1.f), wxColour(255, 255, 255) });
    m_pEntityList->Append(wxS("<Camera>"), reinterpret_cast<void*>(0));
    m_pEntityList->Append(wxS("Item 1"), reinterpret_cast<void*>(1));

    m_pEntityList->Bind(wxEVT_LISTBOX, &MainFrame::EntityListOnSelected, this);
    m_pPropGridMgr->Bind(wxEVT_PG_CHANGED, &MainFrame::PropertyGridOnChanged, this);
    m_pPropGridMgr->Bind(wxEVT_PG_CHANGING, &MainFrame::PropertyGridOnChanging, this);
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

void MainFrame::EntityListOnSelected(wxCommandEvent& event)
{
    auto index = event.GetSelection();
    if (index == wxNOT_FOUND)
    {
        return;
    }

    // Handle the selected entity
    if (index == 0)
    {
        // Camera selected
        DirectX::XMFLOAT3 position, rotate;
        m_pRenderService->GetCamera(position, rotate);
        m_pPropGridMgr->SetPropertyValue("name", wxS("<Camera>"));
        m_pPropGridMgr->SetPropertyValue("position_x", position.x);
        m_pPropGridMgr->SetPropertyValue("position_y", position.y);
        m_pPropGridMgr->SetPropertyValue("position_z", position.z);
        m_pPropGridMgr->SetPropertyValue("rotate_x", rotate.x * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue("rotate_y", rotate.y * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue("rotate_z", rotate.z * 180.f / DirectX::XM_PI);
    }
    else
    {
        // Entity selected
        auto& entity = m_entityList.at(index - 1);
        m_pPropGridMgr->SetPropertyValue("name", entity.name);
        m_pPropGridMgr->SetPropertyValue("position_x", entity.position.x);
        m_pPropGridMgr->SetPropertyValue("position_y", entity.position.y);
        m_pPropGridMgr->SetPropertyValue("position_z", entity.position.z);
        m_pPropGridMgr->SetPropertyValue("rotate_x", entity.rotate.x * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue("rotate_y", entity.rotate.y * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue("rotate_z", entity.rotate.z * 180.f / DirectX::XM_PI);
        m_pPropGridMgr->SetPropertyValue("scale_x", entity.scale.x);
        m_pPropGridMgr->SetPropertyValue("scale_y", entity.scale.y);
        m_pPropGridMgr->SetPropertyValue("scale_z", entity.scale.z);
        m_pPropGridMgr->SetPropertyValue("color", entity.color);
    }
}

void MainFrame::PropertyGridOnChanged(wxPropertyGridEvent& event)
{
    auto index = m_pEntityList->GetSelection();
    if (index == wxNOT_FOUND)
        return;

    auto propertyName = event.GetPropertyName();

    static const std::unordered_map<wxString, float DirectX::XMFLOAT3::*> propertyToVectorComponent = {
        { "position_x", &DirectX::XMFLOAT3::x },
        { "position_y", &DirectX::XMFLOAT3::y },
        { "position_z", &DirectX::XMFLOAT3::z },
        { "rotate_x", &DirectX::XMFLOAT3::x },
        { "rotate_y", &DirectX::XMFLOAT3::y },
        { "rotate_z", &DirectX::XMFLOAT3::z },
        { "scale_x", &DirectX::XMFLOAT3::x },
        { "scale_y", &DirectX::XMFLOAT3::y },
        { "scale_z", &DirectX::XMFLOAT3::z }
    };

    if (index == 0)
    {
        // Camera property changed
        DirectX::XMFLOAT3 position, rotate;
        m_pRenderService->GetCamera(position, rotate);

        float DirectX::XMFLOAT3::* const field = propertyToVectorComponent.at(propertyName);
        DirectX::XMFLOAT3* target = nullptr;
        if (propertyName == "position_x" || propertyName == "position_y" || propertyName == "position_z")
        {
            target = &position;
        }
        else if (propertyName == "rotate_x" || propertyName == "rotate_y" || propertyName == "rotate_z")
        {
            target = &rotate;
        }

        target->*field = event.GetPropertyValue().GetDouble();
        m_pRenderService->SetCamera(position, rotate);
    }
    else
    {
        auto& item = m_entityList.at(index - 1);
        if (propertyName == "name")
        {
            // Handle name change
            item.name = event.GetPropertyValue().GetString();
            m_pEntityList->SetString(index, item.name);
        }
        else
        {
            auto itFieldTable = propertyToVectorComponent.find(propertyName);
            if (itFieldTable != propertyToVectorComponent.end())
            {
                float DirectX::XMFLOAT3::* const field = itFieldTable->second;
                DirectX::XMFLOAT3* target = nullptr;
                float valocity = 1.f;
                if (propertyName == "position_x" || propertyName == "position_y" || propertyName == "position_z")
                {
                    target = &item.position;
                }
                else if (propertyName == "rotate_x" || propertyName == "rotate_y" || propertyName == "rotate_z")
                {
                    target = &item.rotate;
                    valocity = DirectX::XM_PI / 180.f; // Convert radians to degrees for rotation
                }
                else if (propertyName == "scale_x" || propertyName == "scale_y" || propertyName == "scale_z")
                {
                    target = &item.scale;
                }

                target->*field = event.GetPropertyValue().GetDouble() * valocity;

                m_pRenderService->SetObjectPosition(item.renderEntityId, item.position);
                m_pRenderService->SetObjectRotate(item.renderEntityId, item.rotate);
                m_pRenderService->SetObjectScale(item.renderEntityId, item.scale);
            }
            else if (propertyName == "color")
            {
                item.color << event.GetPropertyValue();
                m_pRenderService->SetObjectColor(item.renderEntityId, DirectX::XMFLOAT3{ item.color.Red() / 255.f, item.color.Green() / 255.f, item.color.Blue() / 255.f });
            }
        }
    }
}

void MainFrame::PropertyGridOnChanging(wxPropertyGridEvent& event)
{
    auto index = m_pEntityList->GetSelection();
    if (index == wxNOT_FOUND)
    {
        event.Veto();
    }

    auto propertyName = event.GetPropertyName();
    if (index != 0)
        return;
    

    // Camera property changing
    if (propertyName == "position_x" || propertyName == "position_y" || propertyName == "position_z")
    {
        return;
    }

    if (propertyName == "rotate_x" || propertyName == "rotate_y" || propertyName == "rotate_z")
    {
        return;
    }

    event.Veto();
}
