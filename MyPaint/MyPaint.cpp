#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

// GDI+는 쓰기 전에 시작하고, GDI+ 객체가 모두 사라진 뒤에 끝내야 한다.
class GdiPlusSession
{
public:
    GdiPlusSession()
    {
        const Gdiplus::GdiplusStartupInput input;
        Gdiplus::GdiplusStartup(&m_token, &input, nullptr);
    }
    ~GdiPlusSession() { Gdiplus::GdiplusShutdown(m_token); }
    GdiPlusSession(const GdiPlusSession&) = delete;
    GdiPlusSession& operator=(const GdiPlusSession&) = delete;

private:
    ULONG_PTR m_token = 0;
};

} // namespace

BEGIN_MESSAGE_MAP(CMyPaintApp, CWinApp)
END_MESSAGE_MAP()

CMyPaintApp theApp;

CMyPaintApp::CMyPaintApp()
{
}

BOOL CMyPaintApp::InitInstance()
{
    // 매니페스트의 모니터별 DPI(버전 1)는 제목 표시줄과 대화 상자 컨트롤을 다시 배율하지 않는다.
    // 이 스레드에서 만드는 창에는 Windows가 이를 처리해 주는 버전 2를 적용한다.
    ::SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    CWinApp::InitInstance();

    const GdiPlusSession gdiPlus;

    CMyPaintDlg dlg;
    if (__argc > 1)
    {
        // 탐색기의 '연결 프로그램'으로 열었을 때. 상대 경로는 현재 폴더가 바뀌면 다른 파일을 가리키므로 미리 바꿔 둔다.
        wchar_t fullPath[MAX_PATH]{};
        const DWORD length = ::GetFullPathName(__wargv[1], MAX_PATH, fullPath, nullptr);
        dlg.SetStartupFile(length > 0 && length < MAX_PATH ? fullPath : __wargv[1]);
    }
    m_pMainWnd = &dlg;
    dlg.DoModal();

    return FALSE;
}
