#pragma once

#include "CanvasView.h"
#include "ColorPanel.h"
#include "IconToolBar.h"
#include "InspectionPanel.h"
#include "PaintDocument.h"
#include "Resource.h"

// 주 대화 상자. 그림(PaintDocument), 캔버스(CCanvasView), 도구 모음과 검사 패널을 연결한다.
//  - MyPaintDlg.cpp:         창 만들기, 배치, 상태 표시, 캔버스 알림
//  - MyPaintDlgCommands.cpp: 메뉴, 도구 모음, 단축키로 실행하는 명령
class CMyPaintDlg : public CDialog, private CanvasListener
{
public:
    explicit CMyPaintDlg(CWnd* pParent = nullptr);

    // 창이 뜨자마자 열 파일(명령줄 인수).
    void SetStartupFile(const CString& path) { m_startupFile = path; }

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_MYPAINT_DIALOG };
#endif

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* message) override;
    void OnOK() override {}     // Enter로 창이 닫히지 않게 한다
    void OnCancel() override {} // Esc도 마찬가지다. 닫기 단추는 OnClose가 처리한다

    // ---- 창 ----
    afx_msg void OnClose();
    afx_msg BOOL OnQueryEndSession();
    afx_msg void OnSize(UINT type, int width, int height);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg LRESULT OnDpiChanged(WPARAM wParam, LPARAM lParam);
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* bar);
    afx_msg void OnDropFiles(HDROP drop);

    // ---- 파일 ----
    afx_msg void OnFileNew();
    afx_msg void OnFileOpen();
    afx_msg void OnFileSave();
    afx_msg void OnFileSaveAs();
    afx_msg void OnAppExit();

    // ---- 편집 ----
    afx_msg void OnEditUndo();
    afx_msg void OnEditRedo();
    afx_msg void OnEditCut();
    afx_msg void OnEditCopy();
    afx_msg void OnEditPaste();
    afx_msg void OnEditClear();
    afx_msg void OnEditSelectAll();
    afx_msg void OnEditDeselect();

    // ---- 보기 ----
    afx_msg void OnViewZoomIn();
    afx_msg void OnViewZoomOut();
    afx_msg void OnViewZoom100();
    afx_msg void OnViewZoomFit();
    afx_msg void OnViewGrid();

    // ---- 이미지 ----
    afx_msg void OnImageCrop();
    afx_msg void OnImageScale();
    afx_msg void OnImageCanvasSize();
    afx_msg void OnImageTransform(UINT id);
    afx_msg void OnImageClear();

    // ---- 도구와 그리기 설정 ----
    afx_msg void OnSelectTool(UINT id);
    afx_msg void OnWidthIncrease();
    afx_msg void OnWidthDecrease();
    afx_msg void OnShapeStyleClicked(UINT id);
    afx_msg void OnFontClicked();
    afx_msg void OnEditColorClicked();

    // ---- 비전 검사 ----
    afx_msg void OnInspectMode();
    afx_msg void OnInspectBinary();
    afx_msg void OnInspectExport();

    afx_msg void OnHelpUsage();
    DECLARE_MESSAGE_MAP()

private:
    // CanvasListener
    void OnCanvasPointerMoved(const CPoint* imagePoint) override;
    void OnCanvasViewChanged() override;
    void OnCanvasChanged() override;
    void OnColorPicked(COLORREF color, bool asColor2) override;

    int Scale(int value) const;
    void CreateControls();
    void Layout();
    void UpdateTitle();
    void UpdateCommands(); // 메뉴와 도구 모음의 사용 가능 여부와 선택 표시
    void UpdateStatus();

    bool IsKeyForTextInput(const MSG& message) const;

    CString DisplayName() const;
    bool ConfirmDiscard(); // 저장하지 않은 변경을 어떻게 할지 묻는다. 취소하면 false
    bool OpenFile(const CString& path);
    bool SaveFile(bool askPath);
    bool AskSavePath(CString& path);
    void ShowResizeDialog(bool scaleImage);

    void SetTool(ToolType type);
    void SetColor(bool isColor2, COLORREF color);
    void SetWidth(int width);

    void UpdateInspection();

    HICON m_hIcon = nullptr;
    HACCEL m_accelerators = nullptr;
    CString m_startupFile;

    PaintDocument m_document;
    DrawSettings m_settings;
    ToolType m_tool = ToolType::Pencil;
    ToolType m_previousTool = ToolType::Pencil; // 스포이트로 색을 고른 뒤 돌아갈 도구

    CCanvasView m_canvas;
    CIconToolBar m_commandBar;
    CIconToolBar m_toolBox;
    CColorPanel m_colorPanel;
    CSliderCtrl m_widthSlider;
    CStatusBarCtrl m_statusBar;
    CString m_pointerText;

    CInspectionPanel m_inspectionPanel;
    bool m_inspecting = false;
    core::InspectionResult m_inspection;
};
