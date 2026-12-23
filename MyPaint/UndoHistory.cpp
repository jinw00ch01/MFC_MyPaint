#include "pch.h"
#include "UndoHistory.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{

constexpr size_t kMaxSteps = 100;
constexpr size_t kMaxBytes = 512u * 1024 * 1024;

} // namespace

void UndoHistory::Push(State before)
{
    m_redo.clear();
    m_undo.push_back(std::move(before));
    DropOldest();
}

UndoHistory::State UndoHistory::Undo(State current)
{
    ASSERT(CanUndo());
    m_redo.push_back(std::move(current));
    State previous = std::move(m_undo.back());
    m_undo.pop_back();
    return previous;
}

UndoHistory::State UndoHistory::Redo(State current)
{
    ASSERT(CanRedo());
    m_undo.push_back(std::move(current));
    State next = std::move(m_redo.back());
    m_redo.pop_back();
    return next;
}

void UndoHistory::Clear()
{
    m_undo.clear();
    m_redo.clear();
}

void UndoHistory::DropOldest()
{
    size_t bytes = 0;
    for (const State& state : m_undo)
    {
        bytes += state.image.ByteCount();
    }

    // 아주 큰 그림이라도 마지막 한 단계는 되돌릴 수 있게 남긴다.
    while (m_undo.size() > 1 && (m_undo.size() > kMaxSteps || bytes > kMaxBytes))
    {
        bytes -= m_undo.front().image.ByteCount();
        m_undo.pop_front();
    }
}
