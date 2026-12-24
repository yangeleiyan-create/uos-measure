// Copyright (C) 2020 ~ 2021 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
// Adapted from ToolBarWidget / SideBarWidget, deepin-screen-recorder 6.6.39.
// Only the business content and MainWindow callbacks are supplied by the host.
#pragma once
#include <DFloatingWidget>
class QHBoxLayout;
class ToolBarWidget : public Dtk::Widget::DFloatingWidget
{
    Q_OBJECT
public:
    explicit ToolBarWidget(QWidget *parent=nullptr,bool sideBar=false);
    QHBoxLayout *contentLayout()const{return m_layout;}
    void applyTheme(bool dark);
private:
    QHBoxLayout *m_layout;
};
