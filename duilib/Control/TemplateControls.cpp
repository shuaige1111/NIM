#include "StdAfx.h"

// 常用的控件模板统一在 DLL 内实例化，外部项目仍可传入自己的基类。
template class UILIB_API ui::LabelTemplate<ui::Control>;
template class UILIB_API ui::LabelTemplate<ui::Box>;
template class UILIB_API ui::ButtonTemplate<ui::Control>;
template class UILIB_API ui::ButtonTemplate<ui::Box>;
template class UILIB_API ui::CheckBoxTemplate<ui::Control>;
template class UILIB_API ui::CheckBoxTemplate<ui::Box>;
template class UILIB_API ui::OptionTemplate<ui::Control>;
template class UILIB_API ui::OptionTemplate<ui::Box>;
