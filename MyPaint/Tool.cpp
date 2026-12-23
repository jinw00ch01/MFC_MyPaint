#include "pch.h"
#include "Tool.h"

#include "CanvasView.h"
#include "DrawingTools.h"
#include "SelectTool.h"
#include "ShapeTool.h"
#include "TextTool.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

Tool::Tool(CCanvasView& canvas)
    : m_canvas(canvas), m_document(canvas.Document()), m_settings(canvas.Settings())
{
}

HCURSOR Tool::Cursor(CPoint /*imagePoint*/) const
{
    return ::LoadCursor(nullptr, IDC_CROSS);
}

std::unique_ptr<Tool> CreateTool(ToolType type, CCanvasView& canvas)
{
    switch (type)
    {
    case ToolType::Select:
        return std::make_unique<SelectTool>(canvas);
    case ToolType::Pencil:
    case ToolType::Brush:
    case ToolType::Eraser:
        return std::make_unique<FreehandTool>(canvas, type);
    case ToolType::Fill:
        return std::make_unique<FillTool>(canvas);
    case ToolType::Picker:
        return std::make_unique<PickerTool>(canvas);
    case ToolType::Text:
        return std::make_unique<TextTool>(canvas);
    case ToolType::Zoom:
        return std::make_unique<ZoomTool>(canvas);
    default:
        return std::make_unique<ShapeTool>(canvas, type);
    }
}
