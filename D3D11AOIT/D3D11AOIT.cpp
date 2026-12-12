// D3D11AOIT.cpp : 애플리케이션에 대한 진입점을 정의합니다.
//

#include "framework.h"
#include "D3D11AOIT.h"
#include "MainFrame.h"

namespace D3D11AOIT
{
	class App : public wxApp
	{
	public:
		bool OnInit() override;

	};
}

wxIMPLEMENT_APP(D3D11AOIT::App);

namespace D3D11AOIT
{
	bool App::OnInit()
	{
		auto pFrame = new MainFrame{ };
		if (!pFrame->Create(nullptr, wxID_ANY, wxS("D3D11AOIT"), wxDefaultPosition, wxSize{ 800, 600 }))
		{
			delete pFrame;
			return false;
		}

		pFrame->Show(true);
		return true;
	}

}
