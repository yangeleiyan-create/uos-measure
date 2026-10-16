#pragma once
#include <QRect>
#include <QList>
#include <QSize>
#include <QtGlobal>
#include <algorithm>
namespace AnnotationLayout {
inline QRect place(QPoint anchor, QSize size, QSize canvas, const QList<QRect> &used) {
    if(size.width()>canvas.width() || size.height()>canvas.height())return {};
    const int x=qBound(0,anchor.x(),canvas.width()-size.width());
    const int preferred=qBound(0,anchor.y()-size.height()-8,canvas.height()-size.height());
    QList<int> candidates{preferred,0,canvas.height()-size.height()};
    for(const auto &label:used){candidates<<label.top()-size.height()-4<<label.bottom()+5;}
    std::stable_sort(candidates.begin(),candidates.end(),[preferred](int a,int b){return qAbs(a-preferred)<qAbs(b-preferred);});
    for(int y:candidates){
        if(y<0 || y+size.height()>canvas.height())continue;
        QRect candidate(QPoint(x,y),size);bool collision=false;
        for(const auto &label:used)if(label.adjusted(-2,-2,2,2).intersects(candidate)){collision=true;break;}
        if(!collision)return candidate;
    }
    return {};
}
}
