#pragma once

#include "DibImage.h"

#include <deque>

// 실행 취소와 다시 실행 기록. 바뀌기 전의 그림을 통째로 보관하는 방식이라 단순하고,
// 회전이나 크기 조정처럼 그림 크기가 달라지는 작업도 똑같이 되돌릴 수 있다.
// 대신 메모리를 많이 쓰므로 전체 용량을 제한하고 오래된 기록부터 버린다.
class UndoHistory
{
public:
    struct State
    {
        DibImage image;
        int revision = 0; // 저장한 그림과 같은 상태인지 구별하는 번호
    };

    bool CanUndo() const { return !m_undo.empty(); }
    bool CanRedo() const { return !m_redo.empty(); }

    // 새 작업을 기록한다. 되돌렸던 작업은 더 이상 다시 실행할 수 없다.
    void Push(State before);

    // 현재 상태를 반대쪽 기록에 넣고, 돌아갈 상태를 꺼내 준다.
    State Undo(State current);
    State Redo(State current);

    void Clear();

private:
    void DropOldest();

    std::deque<State> m_undo;
    std::deque<State> m_redo;
};
