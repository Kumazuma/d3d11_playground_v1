#include "framework.h"
#include "MainFrame.h"
#include <wx/propgrid/manager.h>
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
    pPropPage->Append(new wxPropertyCategory{ wxS("Position"), wxS("position") });
    pPropPage->Append(new wxFloatProperty{ wxS("X"), wxS("position_x") });
    pPropPage->Append(new wxFloatProperty{ wxS("Y"), wxS("position_y") });
    pPropPage->Append(new wxFloatProperty{ wxS("Z"), wxS("position_z") });

    auto pSizer = new(std::nothrow) wxBoxSizer{ wxVERTICAL };
    if (pSizer == nullptr)
        return false;

    pSizer->Add(m_pPropGridMgr, 1, wxEXPAND);
    m_pPropertyPanel->SetSizer(pSizer);

    m_pCentrePanel = new(std::nothrow) wxControl{};
    if (m_pCentrePanel == nullptr)
        return false;

    m_pCentrePanel->Create(this, wxID_ANY);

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
    m_auiMgr.AddPane(m_pCentrePanel, wxAuiPaneInfo().Center().Caption("Centre Panel").CaptionVisible(false));
    m_auiMgr.Update();
    
    m_pRenderService = new(std::nothrow) AoitRenderService{ m_pCentrePanel };

    m_pCentrePanel->Bind(wxEVT_SIZE, &MainFrame::CentrePanelOnSized, this);
    m_pRenderTimer = new(std::nothrow) wxTimer{ this, ID::RenderTimer };
    m_pRenderTimer->Start(1000/30);
    Bind(wxEVT_TIMER, &MainFrame::RenderTimerOnTick, this, ID::RenderTimer);
    auto obj = m_pRenderService->AddObject(ObjectType::Cube);
    m_pRenderService->SetObjectScale(obj, {.5f, .5f, .5f});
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
