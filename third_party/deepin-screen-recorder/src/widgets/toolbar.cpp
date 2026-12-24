// Copyright (C) 2020 ~ 2021 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
// Surface/layout extraction from upstream commit
// 1b34a5d70a8d237d7e2a72a09ff7f66bf18be64c, src/widgets/toolbar.cpp
// and src/widgets/sidebar.cpp. See README.md.
#include "toolbar.h"
#include <DBlurEffectWidget>
#include <DGuiApplicationHelper>
#include <QHBoxLayout>
using namespace Dtk::Widget;
namespace { const int TOOLBAR_HEIGHT = 68; }
ToolBarWidget::ToolBarWidget(QWidget *parent,bool sideBar):DFloatingWidget(parent)
{
    setBlurBackgroundEnabled(true);
    blurBackground()->setRadius(30);
    blurBackground()->setMode(DBlurEffectWidget::GaussianBlur);
    blurBackground()->setBlurEnabled(true);
    blurBackground()->setBlendMode(DBlurEffectWidget::InWidgetBlend);
    applyTheme(Dtk::Gui::DGuiApplicationHelper::instance()->applicationPalette().color(QPalette::Window).lightness()<128);
    setFixedHeight(TOOLBAR_HEIGHT);
    m_layout=new QHBoxLayout;
    m_layout->setContentsMargins(sideBar?10:0,0,sideBar?10:0,0);
    m_layout->setSpacing(0);
    setLayout(m_layout);
}
void ToolBarWidget::applyTheme(bool dark)
{
    if(!dark)blurBackground()->setMaskColor(QColor(0xF7,0xF7,0xF7,153));
    else blurBackground()->setMaskColor(QColor(0,0,0,76));
}
