#pragma once

#include "DibImage.h"
#include "UndoHistory.h"

#include <optional>

// 편집 중인 그림의 상태: 픽셀, 선택 영역, 실행 취소 기록, 파일 경로.
// 화면이나 마우스는 알지 못하며, 도구와 대화 상자가 이 클래스를 통해서만 그림을 바꾼다.
class PaintDocument
{
public:
    PaintDocument();

    // ---- 그림과 파일 ----
    void Reset(DibImage image, const CString& path); // 새 그림이나 연 파일로 바꾸고 기록을 비운다
    const DibImage& Image() const { return m_image; }
    CSize Size() const { return m_image.Size(); }
    const CString& Path() const { return m_path; }
    bool IsModified() const;
    void MarkSaved(const CString& path);

    // ---- 편집 한 번이 실행 취소 한 단계가 된다 ----
    // BeginEdit -> EditImage로 그리기 -> EndEdit(확정) 또는 CancelEdit(되돌림)
    void BeginEdit();
    DibImage& EditImage();
    void RevertPart(const CRect& rc); // 끌기 미리 보기를 다시 그리기 전에 rc 부분만 되돌린다
    void EndEdit();
    void CancelEdit();

    // ---- 실행 취소 ----
    bool CanUndo() const { return m_snapshot.has_value() || m_history.CanUndo(); }
    bool CanRedo() const { return !m_snapshot.has_value() && m_history.CanRedo(); }
    void Undo();
    void Redo();

    // ---- 선택 영역 ----
    // 처음에는 그림의 한 부분을 가리키기만 한다. 옮기기 시작하면 그 부분을 떼어 내
    // 그림 위에 '떠 있는' 이미지로 들고 있다가, 선택을 풀 때 그림에 합친다.
    bool HasSelection() const { return !m_selection.IsRectEmpty(); }
    bool IsFloating() const { return !m_floating.IsEmpty(); }
    CRect Selection() const { return m_selection; }
    const DibImage& FloatingImage() const { return m_floating; }

    void Select(const CRect& rc); // 떠 있던 것은 합치고 새 영역을 고른다
    void Deselect();
    void LiftSelection(COLORREF background);
    void MoveSelectionTo(CPoint topLeft);
    void StampSelection(); // 떠 있는 이미지를 그 자리에 찍고 계속 들고 있는다
    void DeleteSelection(COLORREF background);
    void PasteImage(DibImage image, CPoint topLeft, COLORREF background);
    DibImage CopySelection() const;

    // 화면에 보이는 그대로(떠 있는 이미지를 합친) 그림.
    DibImage Flattened() const;

    // ---- 이미지 명령 ----
    void CropToSelection();
    void Transform(core::Transform transform, COLORREF background); // 선택 영역이 있으면 그 부분만
    void ResizeCanvas(CSize size, COLORREF background);
    void ScaleImage(CSize size);
    void ClearImage(COLORREF background);

private:
    void TakeSnapshot();
    void ReplaceImage(DibImage image);
    void DropSelection();

    DibImage m_image;
    CString m_path;

    UndoHistory m_history;
    std::optional<DibImage> m_snapshot; // 편집을 시작하기 전의 그림. 편집 중일 때만 있다.
    int m_revision = 0;                 // 그림이 바뀔 때마다 새 번호를 받는다.
    int m_nextRevision = 1;
    int m_savedRevision = 0;

    CRect m_selection{ 0, 0, 0, 0 };
    DibImage m_floating;
};
