// Copyright (C) 2020 ~ 2021 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "colortoolwidget.h"





#include <DSlider>
#include <DLineEdit>
#include <DPalette>
#include <QButtonGroup>
#include <QStyleFactory>
#include <QDebug>


DGUI_USE_NAMESPACE
DWIDGET_USE_NAMESPACE

namespace {
const int TOOLBAR_HEIGHT = 50;
const int TOOLBAR_WIDTH = 120;
const QSize TOOL_BUTTON_SIZE = QSize(18, 18);
const QSize TOOL_ICON_SIZE = QSize(14, 14);
}

ColorToolWidget::ColorToolWidget(DWidget *parent) : DLabel(parent)
{
    initWidget();
    m_function = "rectangle";
}

ColorToolWidget::~ColorToolWidget()
{
}

void ColorToolWidget::initWidget()
{
    setFixedSize(TOOLBAR_WIDTH, TOOLBAR_HEIGHT);
    setMouseTracking(true);
    setAcceptDrops(true);
//    this->setAttribute(Qt::WA_StyledBackground,true);
//    this->setStyleSheet("background-color:rgb(120,120,120)");
    initColorLabel();
}


void ColorToolWidget::initColorLabel()
{
    //颜色按钮租
    m_colorButtonGroup = new QButtonGroup(this);
    m_colorButtonGroup->setExclusive(true);

    //主布局
    m_baseLayout = new QGridLayout();
    //获取颜色枚举对象
    m_buttonColors = {"Black","Gray","White","Red","Orange","Yellow","LightLime","Aquamarine","Green","Blue","Purple","DarkBlue"};
    for (int i = 0; i < m_buttonColors.size(); i++) {

        //颜色按钮
        ToolButton *colorButton = new ToolButton();
//        colorButton->setAttribute(Qt::WA_StyledBackground,true);
//        colorButton->setStyleSheet("background-color:rgb(0,120,120)");
        //设置自定义属性
        colorButton->setProperty("name", m_buttonColors.at(i));
        colorButton->setCheckable(true);
        // Same values as upstream BaseUtils::ButtonColors; model owns persistence.
        const QStringList values{"#000000","#7D7D7D","#FFFFFF","#F82A2A","#FF8100","#FFF100","#CDFF00","#1EE9A8","#006D06","#0089F7","#7600AC","#0C00A0"};
        colorButton->setProperty("color",values[i]);
        //设置自动化名称
        colorButton->setAccessibleName(m_buttonColors.at(i));
        colorButton->setObjectName(m_buttonColors.at(i)+"_button");
        //是固定按钮的高度
        colorButton->setFixedSize(TOOL_BUTTON_SIZE);
        //设置按钮为圆形20
//        colorButton->setStyleSheet(QString("QPushButton#{border-radius:%1px}").arg(TOOL_BUTTON_SIZE.width() / 2));
        //设置按钮图标
        QString iconPath = QString(":/color_pen/%1.svg").arg(m_buttonColors.at(i));
        QIcon icon(iconPath);
        colorButton->setIcon(icon);
        
        QSize adjustedIconSize;
        if (devicePixelRatioF() > 1.0) {
            adjustedIconSize = QSize(static_cast<int>(TOOL_ICON_SIZE.width() * 0.8), 
                                   static_cast<int>(TOOL_ICON_SIZE.height() * 0.8));
        } else {
            adjustedIconSize = TOOL_ICON_SIZE - QSize(2, 2);
        }
        colorButton->setIconSize(adjustedIconSize);
        m_colorButtonGroup->addButton(colorButton);
        m_colorButtonGroup->setId(colorButton, i);
        if (i < m_buttonColors.size() / 2) {
            //第一排
            m_baseLayout->addWidget(colorButton,0,i);
        } else {
            //第二排
            m_baseLayout->addWidget(colorButton,1,i-m_buttonColors.size() / 2);
        }
        //qDebug() << "==========colorButton" << i << "===========";
    }

//    m_baseLayout->addLayout(upHBox);
//    m_baseLayout->addSpacing(2);
//    m_baseLayout->addLayout(downHBox);
//    m_baseLayout->addSpacing(2);
    setLayout(m_baseLayout);

    //响应点击颜色按钮事件
    connect(m_colorButtonGroup, QOverload<QAbstractButton *>::of(&QButtonGroup::buttonClicked),
    [ = ](QAbstractButton * button) {
        //获取当前点击的按钮
        ToolButton *tempColorBtn = static_cast<ToolButton *>(button) ;
        if (tempColorBtn->isChecked()) {
            m_isChecked = true;
            tempColorBtn->update();
            //发射当前点击按钮的名称
            emit colorChecked(tempColorBtn->property("color").toString());
            //将当前点击的颜色按钮写入到配置文件
        }
    });
}

// UOS Measure adaptation: synchronize selection without clicking/writing settings.
void ColorToolWidget::setColor(const QColor &color)
{
    m_colorButtonGroup->setExclusive(false);
    for(auto button:m_colorButtonGroup->buttons())
        button->setChecked(QColor(button->property("color").toString())==color);
    m_colorButtonGroup->setExclusive(true);
}
