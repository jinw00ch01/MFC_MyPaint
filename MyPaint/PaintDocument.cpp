#include "pch.h"
#include "PaintDocument.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

constexpr int kDefaultWidth = 1152;
constexpr int kDefaultHeight = 648;
constexpr COLORREF kWhite = RGB(255, 255, 255);

} // namespace

PaintDocument::PaintDocument() : m_image(kDefaultWidth, kDefaultHeight, kWhite)
{
}

// ---------------------------------------------------------------- 그림과 파일

void PaintDocument::Reset(DibImage image, const CString& path)
{
    DropSelection();
    m_snapshot.reset();
    m_history.Clear();
    m_image = std::move(image);
    m_path = path;
    m_revision = m_nextRevision++;
    m_savedRevision = m_revision;
}

bool PaintDocument::IsModified() const
{
    return m_snapshot.has_value() || m_revision != m_savedRevision;
}

void PaintDocument::MarkSaved(const CString& path)
{
    m_path = path;
    m_savedRevision = m_revision;
}

// ---------------------------------------------------------------- 편집

void PaintDocument::TakeSnapshot()
{
    ASSERT(!m_snapshot.has_value());
    m_snapshot.emplace(m_image);
}

void PaintDocument::BeginEdit()
{
    Deselect(); // 떠 있던 선택 영역이 있으면 먼저 합쳐서 별도의 단계로 남긴다.
    TakeSnapshot();
}

DibImage& PaintDocument::EditImage()
{
    ASSERT(m_snapshot.has_value());
    return m_image;
}

void PaintDocument::RevertPart(const CRect& rc)
{
    ASSERT(m_snapshot.has_value());
    m_image.Paste(*m_snapshot, rc, rc.TopLeft());
}

void PaintDocument::EndEdit()
{
    if (!m_snapshot.has_value())
    {
        return;
    }
    // 같은 색으로 채운 경우처럼 실제로 바뀐 것이 없으면 기록하지 않는다.
    if (!m_image.HasSamePixels(*m_snapshot))
    {
        m_history.Push({ std::move(*m_snapshot), m_revision });
        m_revision = m_nextRevision++;
    }
    m_snapshot.reset();
}

void PaintDocument::CancelEdit()
{
    if (m_snapshot.has_value())
    {
        m_image = std::move(*m_snapshot);
        m_snapshot.reset();
    }
    DropSelection();
}

void PaintDocument::Undo()
{
    if (m_snapshot.has_value())
    {
        CancelEdit(); // 떠 있는 선택 영역은 옮기거나 붙여넣기 전으로 돌아간다.
        return;
    }
    if (m_history.CanUndo())
    {
        DropSelection();
        UndoHistory::State previous = m_history.Undo({ std::move(m_image), m_revision });
        m_image = std::move(previous.image);
        m_revision = previous.revision;
    }
}

void PaintDocument::Redo()
{
    if (CanRedo())
    {
        DropSelection();
        UndoHistory::State next = m_history.Redo({ std::move(m_image), m_revision });
        m_image = std::move(next.image);
        m_revision = next.revision;
    }
}

// ---------------------------------------------------------------- 선택 영역

void PaintDocument::DropSelection()
{
    m_selection.SetRectEmpty();
    m_floating = DibImage();
}

void PaintDocument::Select(const CRect& rc)
{
    Deselect();
    m_selection.IntersectRect(rc, m_image.Bounds());
}

void PaintDocument::Deselect()
{
    if (IsFloating())
    {
        m_image.Paste(m_floating, m_selection.TopLeft());
        EndEdit();
    }
    DropSelection();
}

void PaintDocument::LiftSelection(COLORREF background)
{
    if (!HasSelection() || IsFloating())
    {
        return;
    }
    TakeSnapshot();
    m_floating = m_image.Extract(m_selection, background);
    m_image.FillRect(m_selection, background);
}

void PaintDocument::MoveSelectionTo(CPoint topLeft)
{
    ASSERT(IsFloating());
    m_selection.MoveToXY(topLeft);
}

void PaintDocument::StampSelection()
{
    ASSERT(IsFloating());
    m_image.Paste(m_floating, m_selection.TopLeft());
}

void PaintDocument::DeleteSelection(COLORREF background)
{
    if (!HasSelection())
    {
        return;
    }
    if (!IsFloating())
    {
        TakeSnapshot();
        m_image.FillRect(m_selection, background);
    }
    // 떠 있던 이미지는 합치지 않고 버리면 지운 것과 같다.
    DropSelection();
    EndEdit();
}

void PaintDocument::PasteImage(DibImage image, CPoint topLeft, COLORREF background)
{
    Deselect();

    // 붙여 넣을 이미지가 더 크면 그림판처럼 캔버스를 넓힌다.
    const CSize needed((std::max)(m_image.Width(), image.Width()), (std::max)(m_image.Height(), image.Height()));
    TakeSnapshot();
    if (needed != m_image.Size() && DibImage::IsValidSize(needed.cx, needed.cy))
    {
        m_image = m_image.Extract(CRect(CPoint(0, 0), needed), background);
        topLeft = CPoint(0, 0);
    }
    m_selection = CRect(topLeft, image.Size());
    m_floating = std::move(image);
}

DibImage PaintDocument::CopySelection() const
{
    if (IsFloating())
    {
        return m_floating;
    }
    return m_image.Extract(m_selection, kWhite);
}

DibImage PaintDocument::Flattened() const
{
    DibImage result = m_image;
    if (IsFloating())
    {
        result.Paste(m_floating, m_selection.TopLeft());
    }
    return result;
}

// ---------------------------------------------------------------- 이미지 명령

void PaintDocument::ReplaceImage(DibImage image)
{
    BeginEdit();
    m_image = std::move(image);
    EndEdit();
}

void PaintDocument::CropToSelection()
{
    CRect area;
    if (!area.IntersectRect(m_selection, m_image.Bounds()))
    {
        return;
    }
    Deselect();
    ReplaceImage(m_image.Extract(area, kWhite));
}

void PaintDocument::Transform(core::Transform transform, COLORREF background)
{
    if (!HasSelection())
    {
        ReplaceImage(m_image.Transformed(transform));
        return;
    }

    LiftSelection(background);
    m_floating = m_floating.Transformed(transform);
    // 가로세로가 바뀌어도 가운데가 제자리에 있도록 옮긴다.
    const CPoint topLeft(m_selection.left + (m_selection.Width() - m_floating.Width()) / 2,
        m_selection.top + (m_selection.Height() - m_floating.Height()) / 2);
    m_selection = CRect(topLeft, m_floating.Size());
}

void PaintDocument::ResizeCanvas(CSize size, COLORREF background)
{
    Deselect();
    ReplaceImage(m_image.Extract(CRect(CPoint(0, 0), size), background));
}

void PaintDocument::ScaleImage(CSize size)
{
    Deselect();
    ReplaceImage(m_image.Scaled(size));
}

void PaintDocument::ClearImage(COLORREF background)
{
    ReplaceImage(DibImage(m_image.Width(), m_image.Height(), background));
}
