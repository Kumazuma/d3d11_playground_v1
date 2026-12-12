#pragma once
#include "framework.h"

class AoitRenderService;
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
private:
    wxAuiManager m_auiMgr;
    wxPanel* m_pPropertyPanel;
    wxPropertyGridManager* m_pPropGridMgr;
    wxControl* m_pCentrePanel;
    wxTimer* m_pRenderTimer;
    AoitRenderService* m_pRenderService;
};
