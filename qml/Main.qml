import QtQuick
import QtQuick.Controls as QQC
import "../third_party/dde-control-center" as Dcc
import UosMeasure.Native 1.0
import QtQuick.Window
import QtQuick.Layouts
import org.deepin.dtk 1.0 as D
import org.deepin.dtk.style 1.0 as DS

D.ApplicationWindow {
    id: main
    // Compact launcher: fixed to its content, with room for system fonts and messages.
    width: minimumWidth; height: minimumHeight
    minimumWidth: Math.max(420,logical.implicitWidth+2*DS.Style.dialogWindow.contentHMargin)
    maximumWidth: minimumWidth
    minimumHeight: Math.ceil(mainContent.implicitHeight+2*DS.Style.dialogWindow.contentVMargin+titleBar.height)
    maximumHeight: minimumHeight
    visible: false // Launch directly into measurement; retain this window for existing fallback flows.
    title: "界面测量助手"
    flags: Qt.Window | Qt.WindowTitleHint | Qt.WindowMinimizeButtonHint | Qt.WindowCloseButtonHint
    D.DWindow.enabled: true
    property int mode: appService.preferences.mode
    onClosing: close => {close.accepted=false;main.requestClose()}
    property bool fromShortcut: false
    property bool preparing: false
    property bool enterInspection: false
    property string message: ""
    header: D.TitleBar {
        id: titleBar
        // DTK Widgets keeps inactive titlebar icons in their normal mode on hover.
        // Retain native buttons/backgrounds and restore their original mode binding on activation.
        property var nativeWindowButtons: []
        function collectWindowButtons(item) {
            let buttons=[]
            if(item.icon && ["window_menu","window_minimize","window_close"].indexOf(item.icon.name)>=0)buttons.push(item)
            if(item.children)for(const child of item.children)buttons=buttons.concat(collectWindowButtons(child))
            return buttons
        }
        Component.onCompleted: Qt.callLater(function(){nativeWindowButtons=collectWindowButtons(titleBar)})
        Instantiator {
            model: titleBar.nativeWindowButtons
            delegate: QtObject {
                required property var modelData
                property Binding iconMode: Binding {
                    target: modelData.contentItem
                    property: "mode"
                    value: D.DTK.NormalState
                    when: !main.active
                    restoreMode: Binding.RestoreBindingOrValue
                }
                property Binding iconPalette: Binding {
                    target: modelData.contentItem
                    property: "palette"
                    value: D.DTK.makeIconPalette(D.DTK.inactivePalette)
                    when: !main.active
                    restoreMode: Binding.RestoreBindingOrValue
                }
            }
        }
        leftContent: Item { implicitWidth: 44; implicitHeight: 36 }
        Image { x: 9; anchors.verticalCenter: parent.verticalCenter; width: 32; height: 32; source: "qrc:/assets/logo.png" }
        content: Component { Item {} }
        // Native Widgets menus share the calculator's system style. AppService
        // owns themeMenu (Light / Dark / System) and persists its selection. This object
        // only implements TitleBar's menu interface; it does not draw a control.
        menu: QtObject {
            objectName: "applicationMenuBridge"
            readonly property bool visible: appService.applicationMenuVisible
            property int closePolicy: 0
            function popup(anchor, position) { appService.showApplicationMenu(anchor, position) }
            function close() { appService.closeApplicationMenu() }
        }
        windowButtonGroup: D.WindowButtonGroup {
            id: windowButtons
            anchors.top: parent.top
            anchors.right: parent.right
        }
    }
    ColumnLayout {
        id: mainContent
        // Use DTK compact surface insets; natural height prevents spare space
        // from being distributed between the form controls.
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.leftMargin: DS.Style.dialogWindow.contentHMargin
        anchors.rightMargin: DS.Style.dialogWindow.contentHMargin
        anchors.topMargin: DS.Style.dialogWindow.contentVMargin
        spacing: DS.Style.control.spacing
        NativeCheckBox { id: logical; objectName: "logicalCheckBox"; text: "按系统缩放换算尺寸（px）"; checked: appService.preferences.logical; onClicked: appService.set("logical",checked) }
        D.Label { text: main.message; visible: main.message.length > 0; Layout.fillWidth: true; wrapMode: Text.Wrap }
        D.RecommandButton { objectName:"startMeasurementButton"; text: overlay.annotationSessionActive && !overlay.visible ? "返回标注" : "开始测量"; Layout.fillWidth: true; Layout.topMargin: DS.Style.dialogWindow.contentVMargin-mainContent.spacing; onClicked: main.startMeasurement(false) }
        D.Button {text:"截图标注";visible:!overlay.annotationSessionActive;Layout.fillWidth:true;onClicked:main.startInspection()}
    }
    function performClose(action) {
        if(action===1 && appService.trayAvailable){main.hide();return}
        if(overlay.annotationSessionActive)overlay.requestLeave("quit");else appService.quitApplication()
    }
    function requestClose() {
        if(closeConfirm.visible){closeConfirm.requestActivate();return}
        const action=appService.preferences.closeAction
        if(action===2 || (action===1 && appService.trayAvailable)){performClose(action);return}
        closeConfirm.action=appService.trayAvailable?1:2
        rememberClose.checked=false;closeConfirm.errorText=""
        closeConfirm.show();closeConfirm.requestActivate()
    }
    D.DialogWindow {
        id:closeConfirm
        objectName:"closeConfirmDialog"
        title:"";icon:""
        transientParent:main
        modality:Qt.ApplicationModal
        width:400;height:Math.max(230,closeBody.implicitHeight+60)
        property int action:1
        property string errorText:""
        ColumnLayout {
            id:closeBody
            width:closeConfirm.width-closeConfirm.leftPadding-closeConfirm.rightPadding
            spacing:DS.Style.control.spacing
            Shortcut {sequence:"Esc";enabled:closeConfirm.visible;onActivated:closeConfirm.close()}
            D.Label {text:"请选择您的操作";font:D.DTK.fontManager.t5;Layout.fillWidth:true;horizontalAlignment:Text.AlignHCenter;wrapMode:Text.Wrap}
            D.ButtonGroup {id:closeActions}
            D.RadioButton {objectName:"closeToTrayRadio";Layout.preferredHeight:30;text:"最小化到系统托盘";enabled:appService.trayAvailable;checked:closeConfirm.action===1;D.ButtonGroup.group:closeActions;onClicked:closeConfirm.action=1}
            D.RadioButton {objectName:"closeExitRadio";Layout.preferredHeight:30;text:"退出";checked:closeConfirm.action===2;D.ButtonGroup.group:closeActions;onClicked:closeConfirm.action=2}
            D.CheckBox {id:rememberClose;objectName:"rememberCloseChoice";text:"不再询问"}
            D.Label {visible:closeConfirm.errorText.length>0;text:closeConfirm.errorText;Layout.fillWidth:true;wrapMode:Text.Wrap}
            // uos-design: allow-manual-dialog-action-row — UOS 25 / DTK6 DialogButtonBox's ListView collapses these native buttons to thin bars; reuse music's equal-width DTK button row.
            RowLayout {
                id:closeButtons
                Layout.fillWidth:true
                D.Button {
                    objectName:"cancelCloseButton"
                    text:"取消"
                    Layout.fillWidth:true
                    Layout.preferredWidth:1
                    Layout.maximumWidth:(closeBody.width-closeButtons.spacing)/2
                    onClicked:closeConfirm.close()
                }
                D.Button {
                    objectName:"confirmCloseButton"
                    text:"确定"
                    Layout.fillWidth:true
                    Layout.preferredWidth:1
                    Layout.maximumWidth:(closeBody.width-closeButtons.spacing)/2
                    onClicked:{
                    if(rememberClose.checked && !appService.set("closeAction",closeConfirm.action)){closeConfirm.errorText="未能保存关闭选项，请重试或取消。";return}
                    closeConfirm.close();main.performClose(closeConfirm.action)
                }}
            }
        }
    }
    function startInspection(){if(preparing || overlay.visible || overlay.savingImage)return;enterInspection=true;startMeasurement(false)}
    function startMeasurement(global) {
        if(closeConfirm.visible){closeConfirm.requestActivate();return}
        if(overlay.settingsSuspended){appService.hideSettings();return}
        if(overlay.annotationSessionActive && !overlay.visible && !overlay.savingImage){overlay.resumeCanvas();return}
        if(preparing || overlay.visible || overlay.savingImage) {if(overlay.annotationSessionActive)overlay.notice="当前标注尚未结束，请先完成本轮。";return}
        message="";fromShortcut=global;preparing=true;if(global)desktopShortcut.rememberFocus();appService.hideSettings();main.hide();capture.begin()
    }
    function openSettings(){
        if(overlay.savingImage || overlay.dragging || appService.discardDialogVisible || appService.colorDialogVisible)return
        if(overlay.visible){
            if(textPanel.visible){overlay.saveText();if(textPanel.visible)return}
            overlay.settingsSuspended=true;overlay.clearHover();overlay.hide()
        }
        helpWindow.hide();appService.showSettings(main)
    }
    function openHelp(){if(overlay.visible || overlay.savingImage)return;appService.hideSettings();helpWindow.show();helpWindow.requestActivate()}
    function openAbout(){if(overlay.visible || overlay.savingImage)return;appService.hideSettings();helpWindow.hide();appService.showAbout(main)}
    function showLauncher(){if(overlay.annotationSessionActive && !overlay.visible && !overlay.savingImage){main.show();main.requestActivate();return}if(overlay.annotationSessionActive){overlay.requestLeave("show");return}if(overlay.visible)overlay.leave();main.show();main.requestActivate()}
    Connections {
        target: appService
        function onQuitRequested(){closeConfirm.close();if(overlay.annotationSessionActive)overlay.requestLeave("quit");else appService.quitApplication()}
        function onHelpRequested(){main.openHelp()}
        function onAboutRequested(){main.openAbout()}
        function onSaveFailed(message){main.message=message}
        function onMeasureRequested(){main.startMeasurement(true)}
        function onSettingsRequested(){main.openSettings()}
        function onSettingsClosed(){
            if(!overlay.settingsSuspended)return
            overlay.settingsSuspended=false
            inspectionToolbar.resumeCanvas(main,overlay)
        }
        function onShowRequested(){main.startMeasurement(true)}
        function onPreferencesChanged(){main.mode=appService.preferences.mode;logical.checked=appService.preferences.logical}
    }
    D.DialogWindow {
        id: helpWindow
        objectName: "helpWindow"
        title: "帮助"
        icon: ":/assets/logo.png"
        transientParent: main
        visible: false
        width: 660
        D.ScrollView {
            width: parent.width
            height: 420
            contentWidth: availableWidth
            D.Label {width:helpWindow.width-helpWindow.leftPadding-helpWindow.rightPadding-20;text:appService.helpText;textFormat:Text.RichText;wrapMode:Text.Wrap}
        }
    }
    Shortcut {sequence:"F1";context:Qt.ApplicationShortcut;enabled:!overlay.visible;onActivated:main.openHelp()}
    Shortcut {sequence:"Esc";context:Qt.ApplicationShortcut;enabled:helpWindow.visible && helpWindow.active;onActivated:helpWindow.hide()}
    Connections { target: desktopShortcut; function onActivated() { main.startMeasurement(true) } }
    Connections {
        target: capture
        function onCaptured(source) { main.preparing=false;overlay.inspection=false;overlay.annotationSessionActive=false;annotations.clear();overlay.screen = Qt.application.screens.find(s => s.virtualX === capture.geometry.x && s.virtualY === capture.geometry.y) || Qt.application.screens[0]; overlay.x = capture.geometry.x; overlay.y = capture.geometry.y; overlay.width = capture.geometry.width; overlay.height = capture.geometry.height; snapshot.source = source; overlay.clearHover();overlay.hasResult = false;overlay.notice="";overlay.savedMarks=[];overlay.hideReadout=false;overlay.exportError="";ink.requestPaint();overlay.zoomPinned=appService.preferences.magnifier; overlay.showFullScreen(); overlay.raise(); overlay.requestActivate();overlay.focusCanvas();if(main.enterInspection){main.enterInspection=false;overlay.continueInspection()} }
        function onFailed(message) {main.enterInspection=false;if(overlay.annotationSessionActive){overlay.invalidated=true;context.close();overlay.notice=message;overlay.dragging=false;overlay.clearHover();return}main.preparing=false;overlay.clearHover();overlay.dragging=false;overlay.magnifying=false;overlay.fineAdjusting=false;context.close();overlay.hide();main.message=message;main.show();main.requestActivate()}
    }
    // uos-design: allow-frameless X11 full-screen auxiliary measurement canvas, not a main window.
    Window {
        id: overlay
        title: "UOS 测量覆盖层"
        visible: false
        // X11 screenshot surface must stack above override-redirect utility popups.
        // This only affects the frozen measurement canvas, never the main window.
        flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.BypassWindowManagerHint
        property bool inspection: false
        property bool annotationSessionActive: false
        property bool invalidated: false
        property int tool: 0 // 0 select; 1..3 measurement; 4 arrow; 5 text; 6 color
        property int selectedId: 0
        property var selectedData: ({})
        property var arrowDefaults: ({strokeWidth:1,strokeColor:""})
        property var textDefaults: ({fontPixels:capture.defaultFontPixels(),bold:false,color:""})
        property int editFontPixels: capture.defaultFontPixels()
        property bool editBold: false
        property string editTextColor: ""
        property var rectangleDefaults: ({strokeStyle:"dashed",strokeWidth:1,strokeColor:""})
        readonly property var rectangleStyle: selectedId && selectedData.mode===0 ? Object.assign({strokeStyle:"dashed",strokeWidth:1,strokeColor:""},selectedData) : rectangleDefaults
        function setRectangleStyle(key,value){
            if(dragging || invalidated)return
            if(selectedId && selectedData.mode===0){const m=Object.assign({},selectedData);m[key]=value;annotations.update(selectedId,m)}
            else {const next=Object.assign({},rectangleDefaults);next[key]=value;rectangleDefaults=next}
            ink.requestPaint();focusCanvas()
        }
        property var candidates: []
        property bool settingsSuspended: false
        property bool savingImage: false
        property bool saveRetry: false
        property string lastSavedImage: appService.preferences.lastSavedImage || ""
        property string noticeAction: ""
        onNoticeChanged: noticeAction=""
        function resumeCanvas(){
            if(!annotationSessionActive || savingImage)return
            main.message="";inspectionToolbar.resumeCanvas(main,overlay);focusCanvas()
        }
        function openSavedLocation(){
            if(savingImage || dragging || !lastSavedImage)return
            if(textPanel.visible){saveText();if(textPanel.visible)return}
            const error=appService.openImageLocation(lastSavedImage)
            if(error){saveRetry=true;notice=error;noticeAction="retrySaveImage";return}
            clearHover();hide();main.message="标注已保留，可返回继续编辑。";main.show()
        }
        property string notice: ""
        property string pendingExit: ""
        property string colorFormat: appService.preferences.colorFormat
        readonly property bool canvasKeys: visible && active && !(context.visible || inspectionToolbar.menuVisible) && !appService.discardDialogVisible && !appService.colorDialogVisible && !overlay.savingImage && !textPanel.visible && !invalidated && canvasFocus.activeFocus
        function focusCanvas(){canvasFocus.forceActiveFocus()}
        function quickMarks(){return (annotationSessionActive?annotations.marks:[]).concat(savedMarks)}
        function paintedMarks(){
            if(!inspection)return quickMarks().concat(hasResult?[currentMark()]:[])
            const marks=annotations.marks.map(m=>m.id===selectedId?currentMark():m)
            return hasResult && !selectedId?marks.concat([currentMark()]):marks
        }
        function syncObjects(){
            if(!inspection)return
            const all=annotations.marks
            savedMarks=all.filter(m=>m.id!==selectedId)
            if(selectedId){
                const m=all.find(m=>m.id===selectedId)
                if(m){selectedData=m;ax=m.ax;ay=m.ay;bx=m.bx;by=m.by;main.mode=m.mode;hasResult=true}
                else {selectedId=0;selectedData={};hasResult=false;savedMarks=all;operation="none"}
            }
            ink.requestPaint()
        }
        function clearSelection(){selectedId=0;selectedData={};hasResult=false;operation="none";syncObjects()}
        function selectMark(id,op){
            selectedId=id;operation=op;syncObjects();activeEnd=op==="start"?"start":"end";focusCanvas()
        }
        function continueInspection(){
            if(inspection || dragging || savingImage || invalidated)return
            const existing=savedMarks.concat(hasResult?[currentMark()]:[]), mode=main.mode
            if(annotationSessionActive){for(const mark of existing)annotations.add(mark)}
            else {annotations.begin(Qt.size(width,height),capture.pixels,existing,logical.checked,colorFormat);annotationSessionActive=true}
            inspection=true;invalidated=false;saveRetry=false;notice="绘制工具连续新建；切换选择工具可调整已有标注。";selectedId=0;hasResult=false;tool=mode+1;operation="none";context.close();clearHover();syncObjects();focusCanvas()
        }
        function returnToMeasurement(){
            if(!inspection || dragging || savingImage || invalidated)return
            if(textPanel.visible){saveText();if(textPanel.visible)return}
            clearSelection();inspection=false;savedMarks=[];main.mode=appService.preferences.mode
            hasResult=false;operation="none";context.close();clearHover();notice="";ink.requestPaint();focusCanvas()
        }
        function chooseTool(value){
            if(dragging)return
            if(textPanel.visible){saveText();if(textPanel.visible)return}
            tool=value;candidates=[];clearSelection();clearHover();focusCanvas()
        }
        function requestLeave(action){if(savingImage)return;
            if(dragging){dragging=false;if(selectedId)syncObjects();else clearSelection()}
            pendingExit=action||""
            if(annotationSessionActive && (annotations.dirty || (textPanel.visible && textInput.text.trim().length>0))){appService.confirmDiscard(overlay)}
            else finishInspection()
        }
        function finishInspection(){
            const action=pendingExit;pendingExit="";textPanel.visible=false;leave()
            if(action==="quit")appService.quitApplication();else if(action==="settings")main.openSettings();else if(action==="show")main.showLauncher()
        }
        function recordEdit(){if(inspection && selectedId){const m=currentMark();if(main.mode===5)m.color=capture.sample(ax,ay);annotations.update(selectedId,m)}}
        function historyStep(redo){if(dragging)return;clearHover();if(redo)annotations.redo();else annotations.undo();candidates=[];syncObjects();focusCanvas()}
        function deleteSelected(){if(!selectedId || dragging)return;annotations.remove(selectedId);candidates=[];focusCanvas()}
        function cycleSelection(backwards){
            candidates=candidates.filter(id=>annotations.marks.some(m=>m.id===id))
            if(!inspection || tool!==0 || !candidates.length)return
            const index=candidates.indexOf(selectedId),step=backwards?-1:1
            selectMark(candidates[(index+step+candidates.length)%candidates.length],"move")
        }
        function hitObjects(x,y){
            return annotations.marks.slice().reverse().filter(m=>operationForMark(m,x,y)!=="new")
        }
        function textHit(x,y){return hitObjects(x,y).find(m=>m.mode===4)}
        function pointerOperation(x,y){
            if(!inspection)return operationAt(x,y)
            if(tool!==0)return "new"
            const hits=hitObjects(x,y);return hits.length?operationForMark(hits[0],x,y):"none"
        }
        function openText(x,y,id){
            textPanel.editId=id||0;textPanel.anchorX=id?x-textInput.leftPadding:x;textPanel.anchorY=id?y-textInput.topPadding:y
            const m=id?annotations.marks.find(m=>m.id===id):null
            textInput.text=m?m.text:"";editBold=m?m.bold:textDefaults.bold;editTextColor=m?m.color.toString():textDefaults.color;editFontPixels=m?m.fontPixels:textDefaults.fontPixels
            notice="直接输入文字；点击截图空白处完成，Enter 换行，Esc 取消编辑。";textPanel.visible=true;clearHover();overlay.requestActivate();Qt.callLater(function(){if(textPanel.visible)textInput.forceActiveFocus()})
        }
        function saveText(){
            if(!textInput.text.trim().length){textPanel.visible=false;focusCanvas();return}
            const px=textInput.font.pixelSize,w=Math.ceil(textInput.contentWidth)+2,h=Math.ceil(textInput.contentHeight)+2
            if(w>width || h>height){notice="文字超出截图范围，请缩短内容或减小字号。";return}
            textPanel.anchorX=Math.max(0,Math.min(textPanel.x+textInput.leftPadding,width-w));textPanel.anchorY=Math.max(0,Math.min(textPanel.y+textInput.topPadding,height-h))
            const m={ax:textPanel.anchorX,ay:textPanel.anchorY,bx:textPanel.anchorX+Math.max(1,w),by:textPanel.anchorY+Math.max(1,h),mode:4,text:textInput.text,bold:editBold,accent:false,color:editTextColor.length?editTextColor:strokeColor,fontPixels:px,fontFamily:textInput.font.family,fontStep:0}
            if(textPanel.editId)annotations.update(textPanel.editId,m);else annotations.add(m)
            textPanel.visible=false;notice="文字已保留。选择／调整后可双击文字继续编辑。";clearSelection();focusCanvas()
        }
        Connections {target:annotations;function onChanged(){overlay.syncObjects()}}
        property real ax: 0; property real ay: 0; property real bx: 0; property real by: 0
        property bool hasResult: false
        property string exportError: ""
        property bool hideReadout: false
        property bool magnifying: false
        property bool dragging: false
        property bool hoverZoom: false
        property real lastHoverTime: 0
        readonly property bool lensVisible: visible && !textPanel.visible && !invalidated && !(context.visible || inspectionToolbar.menuVisible) && (colorSampling || !appService.colorDialogVisible && (inspection && tool===6 || zoomPinned || magnifying || (appService.preferences.autoMagnifier && (hoverZoom || (dragging && operation!=="move") || (fineAdjusting && operation!=="move")))))
        function clearHover(){hoverDelay.stop();hoverZoom=false;lastHoverTime=0}
        function hoverEligible(){
            if(inspection && (tool===0 || tool===5))return false
            if(!hasResult)return true
            const l=Math.min(ax,bx),r=Math.max(ax,bx),t=Math.min(ay,by),b=Math.max(ay,by)
            if(main.mode===1)return pointerX>=l-12 && pointerX<=r+12 && Math.abs(pointerY-ay)<=12
            if(main.mode===2)return pointerY>=t-12 && pointerY<=b+12 && Math.abs(pointerX-ax)<=12
            return pointerX>=l-8 && pointerX<=r+8 && pointerY>=t-8 && pointerY<=b+8 && (Math.abs(pointerX-l)<=8 || Math.abs(pointerX-r)<=8 || Math.abs(pointerY-t)<=8 || Math.abs(pointerY-b)<=8)
        }
        function hoverAt(x,y){
            const now=Date.now(),distance=Math.hypot(x-pointerX,y-pointerY),elapsed=now-lastHoverTime
            pointerX=x;pointerY=y;lastHoverTime=now
            if(dragging || (context.visible || inspectionToolbar.menuVisible) || !appService.preferences.autoMagnifier || !hoverEligible()){hoverDelay.stop();hoverZoom=false;return}
            if(distance>6 || (distance>2 && elapsed<16))hoverZoom=false
            if(!hoverZoom)hoverDelay.restart()
        }
        Timer {id:hoverDelay;interval:250;onTriggered:overlay.hoverZoom=overlay.visible && !overlay.dragging && !(context.visible || inspectionToolbar.menuVisible) && appService.preferences.autoMagnifier && overlay.hoverEligible()}
        property bool fineAdjusting: false
        property bool zoomPinned: false
        property real magnification: appService.preferences.zoom
        property var savedMarks: []
        function currentMark(){return Object.assign({},(!inspection || !selectedId)?(main.mode===0?rectangleDefaults:main.mode===3?arrowDefaults:{}):{},inspection?selectedData:{},{ax:ax,ay:ay,bx:bx,by:by,mode:main.mode,logical:logical.checked,colorFormat:colorFormat})}
        function keep(){if(inspection)return;exportError="";if(!hasResult)return;if(Math.abs(ax-bx)<1&&Math.abs(ay-by)<1)return;savedMarks=savedMarks.concat([currentMark()]);hasResult=false;ink.requestPaint()}
        function saveImage(){saveImageTo(false)}
        function saveImageTo(forceChoose){
            if(!inspection || invalidated || dragging || savingImage)return
            if(textPanel.visible){saveText();if(textPanel.visible)return}
            savingImage=true;syncToolbar()
            const options=inspectionToolbar.saveOptions()
            const path=appService.chooseImageFile(overlay,forceChoose?"":options.directory,options.initial || "")
            if(path && !invalidated){
                const error=capture.saveInspection(path,annotations.marks,main.palette.window.hslLightness<0.5)
                if(!error){
                    annotations.markExported();saveRetry=false;lastSavedImage=path
                    const remembered=appService.set("lastSavedImage",path)
                    if(forceChoose || !options.directory)inspectionToolbar.savedTo(path)
                    notice=appService.savedImageMessage(path)+(remembered?"":"（位置未能记住）")
                    noticeAction="openSavedLocation"
                }else {saveRetry=true;notice=error+" 当前标注已保留。";noticeAction="retrySaveImage"}
            }
            savingImage=false
            requestActivate();focusCanvas();Qt.callLater(syncToolbar)
        }
        function copyImage(){
            if(inspection){
                if(invalidated)return
                if(textPanel.visible){saveText();if(textPanel.visible)return}
                if(capture.copyInspection(annotations.marks,main.palette.window.hslLightness<0.5)){annotations.markExported();notice="已复制图片，可继续标注或结束标注。"}
                else notice="未能复制图片：请检查标注是否过密，或重试。当前内容已保留。"
                focusCanvas();return
            }
            const list=quickMarks().concat(hasResult?[currentMark()]:[])
            if(annotationSessionActive){
                if(capture.copyInspection(list,main.palette.window.hslLightness<0.5)){annotations.markExported();notice="已复制图片，可继续测量或标注。"}else notice="复制失败，当前内容已保留。"
                focusCanvas();return
            }
            if(capture.copyAnnotated(list,main.palette.window.hslLightness<0.5)){main.message="已复制标注截图";leave()}
            else {exportError="标注空间不足，未复制。请减少标注后重试。";Qt.callLater(function(){if(overlay.visible && overlay.exportError.length>0)context.popup()})}
        }

        // uos-design: allow-literal-color explicit user choice: white in dark appearance, black in light appearance.
        property color strokeColor: main.palette.window.hslLightness<0.5?"#ffffff":"#000000"
        readonly property real handleSize: 15
        readonly property real displayPixelRatio: Screen.devicePixelRatio
        readonly property real paintedHandleSize: Math.round(handleSize*displayPixelRatio)/displayPixelRatio
        function handlePosition(value){return Math.round((value-paintedHandleSize/2)*displayPixelRatio)/displayPixelRatio}
        readonly property bool showMeasurementHandles: hasResult && !(context.visible || inspectionToolbar.menuVisible) && !textPanel.visible && (inspection || dragging || fineAdjusting || measurementPointer.containsMouse && hoverEligible())
        onStrokeColorChanged: {ink.requestPaint();lensCrosshair.requestPaint()}
        property real pointerX: width / 2
        property real pointerY: height / 2
        property string operation: "new"
        property real lastX: 0; property real lastY: 0
        property string activeEnd: "end"
        readonly property point samplePoint: measurementSamplePoint()
        function measurementSamplePoint() {
            if(!hasResult || !(dragging || fineAdjusting) || operation==="move")return Qt.point(pointerX,pointerY)
            if(operation==="new" || operation==="end")return Qt.point(bx,by)
            if(operation==="start")return Qt.point(ax,ay)
            const x=operation.includes("l")?ax:operation.includes("r")?bx:Math.max(Math.min(ax,bx),Math.min(Math.max(ax,bx),pointerX))
            const y=operation.includes("t")?ay:operation.includes("b")?by:Math.max(Math.min(ay,by),Math.min(Math.max(ay,by),pointerY))
            return Qt.point(x,y)
        }
        property string result: inspection?capture.inspectionText(currentMark()):capture.measure(ax,ay,bx,by,main.mode,logical.checked)
        function resetMeasurement() {
            clearHover();dragging=false;fineAdjusting=false;fineAdjustTimer.stop()
            hasResult=false;hideReadout=false;exportError="";ink.requestPaint()
        }
        function copyValue(){if(!hasResult)return;notice=capture.copy(result)?"已复制："+result:"复制失败，当前内容已保留。";focusCanvas()}
        function operationAt(x,y) {return hasResult?operationForMark(currentMark(),x,y):"new"}
        function operationForMark(m,x,y) {
            const ax=m.ax,ay=m.ay,bx=m.bx,by=m.by,mode=m.mode
            if(mode===4)return x>=ax && x<=bx && y>=ay && y<=by?"move":"new"
            if(mode===5)return Math.hypot(x-ax,y-ay)<12?"move":"new"
            if(mode!==0) {
                if(Math.hypot(x-ax,y-ay)<12)return "start"
                if(Math.hypot(x-bx,y-by)<12)return "end"
                if(inspection){const dx=bx-ax,dy=by-ay,t=Math.max(0,Math.min(1,((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy||1)));if(Math.hypot(x-ax-t*dx,y-ay-t*dy)<8)return "move"}
                return "new"
            }
            const l=Math.min(ax,bx),r=Math.max(ax,bx),t=Math.min(ay,by),b=Math.max(ay,by)
            if(x<l-8 || x>r+8 || y<t-8 || y>b+8)return "new"
            return (Math.abs(x-l)<8?"l":Math.abs(x-r)<8?"r":"")+(Math.abs(y-t)<8?"t":Math.abs(y-b)<8?"b":"") || "move"
        }
        function cursorFor(op) {
            if(op==="none")return Qt.ArrowCursor
            if(op==="move")return dragging?Qt.ClosedHandCursor:Qt.OpenHandCursor
            if(op==="l" || op==="r")return Qt.SizeHorCursor
            if(op==="t" || op==="b")return Qt.SizeVerCursor
            if(op==="start" || op==="end")return main.mode===3?Qt.SizeAllCursor:main.mode===1?Qt.SizeHorCursor:Qt.SizeVerCursor
            if(op.length===2) {
                // Keep the diagonal correct even after a dragged corner crosses its opposite.
                const flipped=dragging && ((ax>bx)!==(ay>by))
                return ((op==="lt" || op==="rb")!==flipped)?Qt.SizeFDiagCursor:Qt.SizeBDiagCursor
            }
            return Qt.CrossCursor
        }
        function leave() { settingsSuspended=false;inspection=false;annotationSessionActive=false;invalidated=false;textPanel.visible=false;selectedId=0;annotations.clear();main.mode=appService.preferences.mode;savedMarks=[];hasResult=false;snapshot.source="";capture.release();clearHover();magnifying=false;dragging=false;fineAdjusting=false;fineAdjustTimer.stop();context.close();inspectionToolbar.closeMenus();hide();if(main.fromShortcut)desktopShortcut.restoreFocus();else main.hide() }
        onActiveChanged: if(!active) {clearHover();magnifying=false;if(inspection && dragging){dragging=false;if(selectedId)syncObjects();else {hasResult=false;ink.requestPaint()}}else dragging=false;fineAdjusting=false}
        function nudge(dx,dy) {
            if(!hasResult || operation==="none" || operation==="new" || dragging)return
            const sx=logical.checked?1:capture.geometry.width/capture.pixels.width,sy=logical.checked?1:capture.geometry.height/capture.pixels.height
            if(operation==="move") {
                const mx=Math.max(-Math.min(ax,bx),Math.min(width-Math.max(ax,bx),dx*sx))
                const my=Math.max(-Math.min(ay,by),Math.min(height-Math.max(ay,by),dy*sy))
                ax+=mx;bx+=mx;ay+=my;by+=my
                ink.requestPaint();recordEdit();return
            }
            if(main.mode===1)dy=0;if(main.mode===2)dx=0
            if(main.mode===0 && operation!=="new" && operation!=="move" && operation!=="start" && operation!=="end") {
                if(operation.includes("l"))ax=Math.max(0,Math.min(width,ax+dx*sx));else if(operation.includes("r"))bx=Math.max(0,Math.min(width,bx+dx*sx));
                if(operation.includes("t"))ay=Math.max(0,Math.min(height,ay+dy*sy));else if(operation.includes("b"))by=Math.max(0,Math.min(height,by+dy*sy));
            }else if(activeEnd==="start") {ax=Math.max(0,Math.min(width,ax+dx*sx));ay=Math.max(0,Math.min(height,ay+dy*sy))}
            else {bx=Math.max(0,Math.min(width,bx+dx*sx));by=Math.max(0,Math.min(height,by+dy*sy))}
            if(main.mode===1)by=ay;if(main.mode===2)bx=ax
            fineAdjusting=true;fineAdjustTimer.restart();recordEdit()
            ink.requestPaint()
        }
        Timer {id:fineAdjustTimer;interval:800;onTriggered:overlay.fineAdjusting=false}
        Item {
            id: canvasFocus
            anchors.fill: parent
            focus: true
            Keys.onPressed: event => { if(overlay.inspection && event.key===Qt.Key_Tab && overlay.tool===0 && overlay.candidates.length){overlay.cycleSelection(event.modifiers & Qt.ShiftModifier);event.accepted=true;return}if(event.key===Qt.Key_Space) {overlay.magnifying=true;if(!event.isAutoRepeat)console.debug("MAGNIFIER_SHOWN");event.accepted=true} }
            Keys.onReleased: event => { if(event.key===Qt.Key_Space) {if(!event.isAutoRepeat){overlay.magnifying=false;console.debug("MAGNIFIER_HIDDEN")}event.accepted=true} }
        }
        Image { id: snapshot; anchors.fill: parent; cache: false; fillMode: Image.Stretch }
        Canvas {
            onVisibleChanged: if(visible)requestPaint()
            id: ink; anchors.fill: parent
            onPaint: {
                const c=getContext("2d"); c.clearRect(0,0,width,height)
                const marks=overlay.paintedMarks()
                for(const m of marks){
                    const l=Math.min(m.ax,m.bx),t=Math.min(m.ay,m.by),w=Math.abs(m.bx-m.ax),h=Math.abs(m.by-m.ay)
                    if(m.mode===4)continue
                    const quickOutline=!overlay.inspection && m.mode<3 && !m.id
                    c.strokeStyle=quickOutline?"white":(m.mode===0 || m.mode===3) && m.strokeColor?m.strokeColor:overlay.strokeColor;c.lineWidth=quickOutline?1:(m.mode===0||m.mode===3)?(m.strokeWidth||1):1;c.setLineDash(m.mode===0?(m.strokeStyle==="solid"?[]:[4/(m.strokeWidth||1),3/(m.strokeWidth||1)]):(m.mode<3?[4,3]:[]))
                    if(m.mode===0)c.strokeRect(l,t,w,h)
                    else if(m.mode===5){c.beginPath();c.arc(m.ax,m.ay,3,0,Math.PI*2);c.stroke()}
                    else {c.beginPath();c.moveTo(m.ax,m.ay);c.lineTo(m.bx,m.by);if(m.mode===3){const angle=Math.atan2(m.by-m.ay,m.bx-m.ax);c.moveTo(m.bx-10*Math.cos(angle-0.5),m.by-10*Math.sin(angle-0.5));c.lineTo(m.bx,m.by);c.lineTo(m.bx-10*Math.cos(angle+0.5),m.by-10*Math.sin(angle+0.5))}c.stroke()}
                }

            }
        }
        // Reuse the screenshot recorder’s capture handle asset.
        Repeater {
            model: !overlay.showMeasurementHandles || main.mode>=4 ? [] : main.mode===0 ? [[overlay.ax,overlay.ay],[(overlay.ax+overlay.bx)/2,overlay.ay],[overlay.bx,overlay.ay],[overlay.ax,(overlay.ay+overlay.by)/2],[overlay.bx,(overlay.ay+overlay.by)/2],[overlay.ax,overlay.by],[(overlay.ax+overlay.bx)/2,overlay.by],[overlay.bx,overlay.by]] : [[overlay.ax,overlay.ay],[overlay.bx,overlay.by]]
            delegate: Image {
                required property var modelData
                x: overlay.handlePosition(modelData[0]); y: overlay.handlePosition(modelData[1])
                width: overlay.paintedHandleSize; height: width
                z: 1
                objectName: "measurementHandle"
                source: "qrc:/third_party/deepin-screen-recorder/assets/image/other/node.svg"
            }
        }
        // Selection geometry stays in measurement coordinates; DTK owns focus styling.
        Item {
            id: selectionFocus
            objectName: "measurementSelectionFocus"
            visible: overlay.inspection && overlay.hasResult && !(context.visible || inspectionToolbar.menuVisible) && (overlay.operation==="move" || overlay.operation.length===2 || overlay.operation==="start" || overlay.operation==="end")
            readonly property bool whole: overlay.operation==="move"
            readonly property bool start: overlay.operation==="start"
            x: whole ? Math.min(overlay.ax,overlay.bx) : overlay.handlePosition(start || overlay.operation.includes("l") ? overlay.ax : overlay.bx)
            y: whole ? Math.min(overlay.ay,overlay.by) : overlay.handlePosition(start || overlay.operation.includes("t") ? overlay.ay : overlay.by)
            width: whole ? Math.abs(overlay.bx-overlay.ax) : overlay.paintedHandleSize
            height: whole ? Math.abs(overlay.by-overlay.ay) : overlay.paintedHandleSize
            D.FocusBoxBorder {
                // Snap the native outset symmetrically at fractional scale factors.
                readonly property real nativeOutset: borderWidth+DS.Style.control.focusBorderPaddings
                readonly property real alignment: selectionFocus.whole ? 0 : Math.round(nativeOutset*overlay.displayPixelRatio)/overlay.displayPixelRatio-nativeOutset
                x: -alignment; y: -alignment
                width: parent.width+2*alignment; height: parent.height+2*alignment
                // Square corners follow the measured rectangle and square handles.
                radius: 0
                color: D.DTK.palette.highlight
            }
        }
        Rectangle {
            objectName: "measurementSelectedEdge"
            visible: overlay.inspection && overlay.hasResult && !(context.visible || inspectionToolbar.menuVisible) && ["l","r","t","b"].indexOf(overlay.operation)>=0
            readonly property bool verticalEdge: overlay.operation==="l" || overlay.operation==="r"
            width: verticalEdge ? DS.Style.control.focusBorderWidth : Math.abs(overlay.bx-overlay.ax)
            height: verticalEdge ? Math.abs(overlay.by-overlay.ay) : DS.Style.control.focusBorderWidth
            x: verticalEdge ? (overlay.operation==="l"?overlay.ax:overlay.bx)-width/2 : Math.min(overlay.ax,overlay.bx)
            y: verticalEdge ? Math.min(overlay.ay,overlay.by) : (overlay.operation==="t"?overlay.ay:overlay.by)-height/2
            color: D.DTK.palette.highlight
        }
        Repeater {
            model: capture.annotationLabels(overlay.inspection?overlay.paintedMarks():overlay.quickMarks(),overlay.width,overlay.height,main.font)
            delegate: D.FloatingPanel {
                required property var modelData
                objectName: "annotationReadout"
                x:modelData.x;y:modelData.y;width:modelData.width;height:modelData.height
                palette:D.DTK.palette
                D.Label {id:sequenceBadge;x:6;anchors.verticalCenter:parent.verticalCenter;width:modelData.badgeSize; text:modelData.badge; font:modelData.badgeFont; color:D.DTK.palette.windowText}
                D.Label {anchors.left:sequenceBadge.right;anchors.leftMargin:6;anchors.right:parent.right;anchors.rightMargin:6;anchors.verticalCenter:parent.verticalCenter;text:modelData.text;font:main.font;elide:Text.ElideRight;color:D.DTK.palette.windowText}
            }
        }
        Repeater {
            model: overlay.annotationSessionActive?annotations.marks.filter(m=>m.mode===4):[]
            delegate: D.Label {
                required property var modelData
                x:overlay.selectedId===modelData.id?overlay.ax:modelData.ax
                y:overlay.selectedId===modelData.id?overlay.ay:modelData.ay
                width:modelData.bx-modelData.ax;height:modelData.by-modelData.ay
                visible:!textPanel.visible || modelData.id!==textPanel.editId
                text:modelData.text;textFormat:Text.PlainText;wrapMode:Text.Wrap
                font.family:modelData.fontFamily||main.font.family;font.pixelSize:modelData.fontPixels;font.bold:modelData.bold;color:modelData.color
            }
        }
        // Screenshot recorder TopTips: plain white dimensions above the selection.
        D.Label {
            id: readout
            objectName: "measurementReadout"
            visible: overlay.hasResult && main.mode<3 && !overlay.hideReadout
            z: 1
            width: Math.min(overlay.width-8,implicitWidth)
            height: implicitHeight
            x: Math.max(4,Math.min(overlay.width-width-4,Math.min(overlay.ax,overlay.bx)))
            y: Math.min(overlay.ay,overlay.by)>height+3?Math.min(overlay.ay,overlay.by)-height-3:Math.min(overlay.ay,overlay.by)+3
            text: capture.measureCompact(overlay.ax,overlay.ay,overlay.bx,overlay.by,main.mode,logical.checked)
            color: "white"
            elide: Text.ElideRight
        }
        MouseArea {
            id: measurementPointer
            objectName: "measurementPointer"
            anchors.fill: parent; acceptedButtons: Qt.LeftButton | Qt.RightButton; hoverEnabled: true
            preventStealing: true
            enabled: !overlay.invalidated && !appService.colorDialogVisible
            property bool pickingColor: overlay.inspection && overlay.tool===6
            property int canvasCursorShape: {
                if(overlay.inspection && (overlay.tool===0 || overlay.tool===5)){
                    if(overlay.dragging && overlay.selectedId && main.mode===4)return Qt.ClosedHandCursor
                    const hit=overlay.tool===5?overlay.textHit(mouseX,mouseY):overlay.hitObjects(mouseX,mouseY)[0]
                    if(hit && hit.mode===4)return Qt.OpenHandCursor
                    if(overlay.tool===5)return Qt.IBeamCursor
                }
                return overlay.cursorFor(overlay.dragging?overlay.operation:overlay.pointerOperation(mouseX,mouseY))
            }
            onPickingColorChanged: appService.setCanvasCursor(this,pickingColor,canvasCursorShape)
            onCanvasCursorShapeChanged: appService.setCanvasCursor(this,pickingColor,canvasCursorShape)
            Component.onCompleted: appService.setCanvasCursor(this,pickingColor,canvasCursorShape)
            onEntered: overlay.hoverAt(mouseX,mouseY)
            onExited: overlay.clearHover()
            onPressed: mouse => {
                overlay.clearHover();overlay.pointerX=mouse.x;overlay.pointerY=mouse.y
                if(textPanel.visible){overlay.saveText();return}
                if(mouse.button===Qt.RightButton) { if(overlay.inspection)context.popup(mouse.x,mouse.y);return }
                overlay.focusCanvas()
                if(overlay.inspection){
                    if(overlay.tool===5 && !overlay.textHit(mouse.x,mouse.y)){overlay.openText(mouse.x,mouse.y,0);return}
                    if(overlay.tool===6){annotations.add({ax:mouse.x,ay:mouse.y,bx:mouse.x,by:mouse.y,mode:5,color:capture.sample(mouse.x,mouse.y)});return}
                    if(overlay.tool===0 || overlay.tool===5){
                        const hits=overlay.hitObjects(mouse.x,mouse.y).filter(m=>overlay.tool!==5 || m.mode===4);overlay.candidates=hits.map(m=>m.id)
                        if(!hits.length){overlay.clearSelection();return}
                        overlay.selectMark(hits[0].id,overlay.operationForMark(hits[0],mouse.x,mouse.y))
                    }else {overlay.clearSelection();main.mode=overlay.tool-1}
                }
                overlay.exportError="";overlay.dragging=true;overlay.fineAdjusting=false;fineAdjustTimer.stop()
                const l=Math.min(overlay.ax,overlay.bx),r=Math.max(overlay.ax,overlay.bx),t=Math.min(overlay.ay,overlay.by),b=Math.max(overlay.ay,overlay.by)
                overlay.operation=overlay.inspection?((overlay.tool===0 || overlay.tool===5)?overlay.operation:"new"):overlay.operationAt(mouse.x,mouse.y)
                if(overlay.operation!=="new") {
                    if(main.mode===0) {
                        overlay.ax=l;overlay.bx=r;overlay.ay=t;overlay.by=b
                        overlay.activeEnd=overlay.operation.includes("l")||overlay.operation.includes("t")?"start":"end"
                    }else overlay.activeEnd=overlay.operation
                }
                if(overlay.operation==="new") {overlay.activeEnd="end";overlay.ax=mouse.x;overlay.ay=mouse.y;overlay.bx=mouse.x;overlay.by=mouse.y}
                overlay.lastX=mouse.x;overlay.lastY=mouse.y;overlay.hasResult=true;ink.requestPaint()
            }
            onPositionChanged: mouse => {
                overlay.hoverAt(mouse.x,mouse.y)
                if(!(pressedButtons & Qt.LeftButton) || !overlay.dragging)return
                const x=Math.max(0,Math.min(width,mouse.x)),y=Math.max(0,Math.min(height,mouse.y)),op=overlay.operation
                if(op==="new"||op==="end") {overlay.bx=main.mode===2?overlay.ax:x;overlay.by=main.mode===1?overlay.ay:y}
                else if(op==="start") {overlay.ax=main.mode===2?overlay.bx:x;overlay.ay=main.mode===1?overlay.by:y}
                else if(op==="move") {
                    const dx=Math.max(-Math.min(overlay.ax,overlay.bx),Math.min(width-Math.max(overlay.ax,overlay.bx),x-overlay.lastX)),dy=Math.max(-Math.min(overlay.ay,overlay.by),Math.min(height-Math.max(overlay.ay,overlay.by),y-overlay.lastY))
                    overlay.ax+=dx;overlay.bx+=dx;overlay.ay+=dy;overlay.by+=dy
                } else {if(op.includes("l"))overlay.ax=x;if(op.includes("r"))overlay.bx=x;if(op.includes("t"))overlay.ay=y;if(op.includes("b"))overlay.by=y}
                overlay.lastX=x;overlay.lastY=y;ink.requestPaint()
            }
            onReleased: mouse => {
                if(mouse.button===Qt.RightButton && !overlay.inspection){const point=Qt.point(mouse.x,mouse.y);Qt.callLater(function(){if(overlay.visible)inspectionToolbar.showContextMenu(point)});return}
                if(mouse.button!==Qt.LeftButton || !overlay.dragging)return
                overlay.clearHover();overlay.dragging=false
                if(overlay.inspection){
                    if(overlay.operation==="new"){annotations.add(overlay.currentMark());overlay.clearSelection()}
                    else {overlay.recordEdit();overlay.syncObjects()}
                }else if(Math.abs(overlay.bx-overlay.ax)<1 && Math.abs(overlay.by-overlay.ay)<1)overlay.hasResult=false
                else if(overlay.operation==="new")overlay.operation="none"
                ink.requestPaint()
            }
            onDoubleClicked: mouse => {if(overlay.inspection && (overlay.tool===0 || overlay.tool===5) && overlay.selectedId && main.mode===4){overlay.dragging=false;overlay.openText(overlay.ax,overlay.ay,overlay.selectedId)}}
            onCanceled: {overlay.clearHover();overlay.dragging=false;if(overlay.inspection){if(overlay.selectedId)overlay.syncObjects();else overlay.clearSelection()}}

        }
        // Recorder-style 5px inset and 14px coordinate strip, with a 70px preview.
        // Sampling and magnification stay on the original Capture image.
        Item {
            id: magnifier
            objectName: "measurementMagnifier"
            visible: overlay.lensVisible
            enabled: false
            readonly property int previewSize: 70
            width: previewSize+10; height: previewSize+10
            x: Math.max(4,Math.min(overlay.width-width-4,overlay.samplePoint.x+10+width<overlay.width?overlay.samplePoint.x+10:overlay.samplePoint.x-width-10))
            y: Math.max(4,Math.min(overlay.height-height-4,overlay.samplePoint.y+15+height<overlay.height?overlay.samplePoint.y+15:overlay.samplePoint.y-height-15))
            Item {
                x:5;y:5;width:magnifier.previewSize;height:magnifier.previewSize;clip:true
                Image {
                    source: snapshot.source; cache: false; smooth: false
                    width: overlay.width*overlay.magnification; height: overlay.height*overlay.magnification
                    x: parent.width/2-overlay.samplePoint.x*overlay.magnification
                    y: parent.height/2-overlay.samplePoint.y*overlay.magnification
                    fillMode: Image.Stretch
                }
                Canvas {
                    id: lensCrosshair
                    anchors.fill: parent
                    visible: overlay.colorSampling || overlay.inspection && overlay.tool===6
                    onPaint: {
                        const c=getContext("2d");c.clearRect(0,0,width,height)
                        c.strokeStyle=overlay.strokeColor;c.lineWidth=1
                        c.beginPath();c.moveTo(width/2-6,height/2);c.lineTo(width/2+6,height/2);c.moveTo(width/2,height/2-6);c.lineTo(width/2,height/2+6);c.stroke()
                    }
                }
            }
            Rectangle {
                x:5;y:5+magnifier.previewSize-height;width:magnifier.previewSize;height:14
                color:Qt.rgba(0,0,0,125/255)
                D.Label {
                    anchors.fill:parent
                    text: Math.floor((capture.geometry.x+overlay.samplePoint.x)*capture.pixels.width/Math.max(1,capture.geometry.width))+", "+Math.floor((capture.geometry.y+overlay.samplePoint.y)*capture.pixels.height/Math.max(1,capture.geometry.height))
                    color:"white";font.pixelSize:9;elide:Text.ElideRight
                    horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignTop
                }
            }
        }
        D.Menu {
            id: context
            objectName: "measurementContextMenu"
            property var availableActions: []
            onAboutToShow: {
                let actions=[]
                if(overlay.inspection){
                    actions=[{label:"复制标注截图",action:"copyImage"}]
                    if(overlay.selectedId)actions.push({label:"删除选中标注",action:"delete"})
                    if(annotations.canUndo)actions.push({label:"撤销",action:"historyUndo"})
                    if(annotations.canRedo)actions.push({label:"重做",action:"historyRedo"})
                    availableActions=actions;return
                }
                actions.push({label:"添加标注",action:"inspect"})
                if(overlay.hasResult)actions.push({label:"保留当前标注，继续测量",action:"keep"})
                if(overlay.hasResult || overlay.savedMarks.length>0 || overlay.annotationSessionActive)actions.push({label:"复制标注截图",action:"copyImage"})
                if(overlay.savedMarks.length>0)actions.push({label:"撤销上一条标注",action:"undo"})
                if(overlay.hasResult)actions.push({label:"重新测量当前选框",action:"reset"})
                availableActions=actions
            }
            // The capture overlay is a plain Window; use the active application palette.
            palette: D.DTK.palette
            onVisibleChanged: if(visible)overlay.clearHover()
            Instantiator {
                active: context.availableActions.length>0
                model: context.availableActions
                delegate: D.MenuItem {
                    required property var modelData
                    text: modelData.label
                    onTriggered: {
                        if(modelData.action==="inspect")overlay.continueInspection()
                        else if(modelData.action==="delete")overlay.deleteSelected()
                        else if(modelData.action==="historyUndo")overlay.historyStep(false)
                        else if(modelData.action==="historyRedo")overlay.historyStep(true)
                        else if(modelData.action==="keep")overlay.keep()
                        else if(modelData.action==="copyImage")overlay.copyImage()
                        else if(modelData.action==="undo"){overlay.savedMarks=overlay.savedMarks.slice(0,-1);ink.requestPaint()}
                        else overlay.resetMeasurement()
                    }
                }
                onObjectAdded: (index, object) => context.insertItem(index, object)
                onObjectRemoved: (index, object) => context.removeItem(object)
            }
            D.MenuSeparator {}
            D.Menu {
                title: logical.checked?"系统缩放("+Math.round(100*overlay.displayPixelRatio)+"%)":"屏幕原始像素"
                D.MenuItem {
                    objectName: "logicalMeasurementUnit"
                    text: "系统缩放("+Math.round(100*overlay.displayPixelRatio)+"%)"; checkable: true; checked: logical.checked
                    onTriggered: overlay.setMeasurementUnits(true)
                }
                D.MenuItem {
                    objectName: "imageMeasurementUnit"
                    text: "屏幕原始像素"; checkable: true; checked: !logical.checked
                    onTriggered: overlay.setMeasurementUnits(false)
                }
            }
            D.MenuSeparator {}
            D.MenuItem { text: "结束测量"; onTriggered: overlay.requestLeave("") }
        }
        // Native Widgets toolbar uses upstream screenshot ToolButton/resources.
        // This item only exposes its geometry to the existing inline text editor.
        Item {
            id:inspectionBar
            x:inspectionToolbar.geometry.x-overlay.x
            y:inspectionToolbar.geometry.y-overlay.y
            width:inspectionToolbar.geometry.width
            height:inspectionToolbar.geometry.height
            visible:false
        }
        readonly property int propertyMode: selectedId && selectedData.mode!==undefined ? selectedData.mode : tool===1?0:tool===4?3:tool===5?4:-1
        readonly property var activeStroke: propertyMode===0?rectangleStyle:selectedId?selectedData:arrowDefaults
        readonly property var toolbarState: ({
            visible:visible && !context.visible && !appService.discardDialogVisible && !appService.colorDialogVisible && !overlay.savingImage,
            enabled:!invalidated && !dragging, inspection:inspection, tool:tool, propertyMode:propertyMode,
            hasResult:hasResult,hasMarks:quickMarks().length>0,selected:selectedId!==0, copyValue:inspection?((selectedId!==0 && main.mode!==3)||tool===6):hasResult,
            undo:annotations.canUndo, redo:annotations.canRedo, style:activeStroke,
            color:propertyMode===4?(textPanel.visible?editTextColor:selectedId?selectedData.color:textDefaults.color)||strokeColor:activeStroke.strokeColor||strokeColor,
            fontPixels:textPanel.visible?editFontPixels:selectedId && propertyMode===4?selectedData.fontPixels:textDefaults.fontPixels,
            bold:textPanel.visible?editBold:selectedId && propertyMode===4?selectedData.bold:textDefaults.bold,
            logical:logical.checked, scale:overlay.displayPixelRatio, format:colorFormat, sample:tool===6?capture.colorText(capture.sample(pointerX,pointerY),colorFormat):"",
            notice:notice, noticeAction:noticeAction, saveRetry:saveRetry, lastSavedImage:lastSavedImage, dark:main.palette.window.hslLightness<0.5
        })
        Connections {
            target:inspectionToolbar
            function onMenuVisibleChanged(){if(inspectionToolbar.menuVisible)overlay.clearHover();else if(overlay.visible){overlay.requestActivate();overlay.focusCanvas()}}
        }
        onToolbarStateChanged: Qt.callLater(syncToolbar)
        function syncToolbar(){inspectionToolbar.setState(overlay,toolbarState)}
        function setMeasurementUnits(value){
            appService.set("logical",value)
            annotations.setUnits(value)
            ink.requestPaint()
        }
        function applyTextStyle(name,value){
            const immediate=selectedId && !textPanel.visible, id=selectedId
            if(immediate)openText(ax,ay,id)
            if(name==="fontPixels")editFontPixels=value
            else if(name==="bold")editBold=value
            else editTextColor=value
            if(!textPanel.visible || !textPanel.editId){
                const defaults=Object.assign({},textDefaults);defaults[name]=value;textDefaults=defaults
            }
            if(immediate){saveText();if(!textPanel.visible)selectMark(id,"move")}
        }
        function nativeAction(name,value){
            if(name==="modeQuick")returnToMeasurement()
            else if(name==="modeAnnotate")continueInspection()
            else if(name==="tool")chooseTool(value)
            else if(name==="undo" || name==="redo")historyStep(name==="redo")
            else if(name==="delete")deleteSelected()
            else if(name==="copyImage")copyImage()
            else if(name=="saveImage"){saveImage(false);return}
            else if(name=="retrySaveImage"){saveImageTo(true);return}
            else if(name=="openSavedLocation"){openSavedLocation();return}
            else if(name==="savePreferenceFailed")notice="保存位置设置未能写入，下次启动仍使用原设置。"
            else if(name==="settings"){main.openSettings();return}
            else if(name==="logical")setMeasurementUnits(value)
            else if(name==="keep")keep()
            else if(name==="reset")resetMeasurement()
            else if(name==="finish"){requestLeave("");return}
            else if(name==="copyValue"){
                if(!inspection || selectedId)copyValue()
                else if(tool===6){const value=capture.colorText(capture.sample(pointerX,pointerY),colorFormat);notice=capture.copy(value)?"已复制："+value:"复制失败，当前内容已保留。"}
            }
            else if(name==="format"){appService.set("colorFormat",value);annotations.setColorFormat(value)}
            else if(name==="customColor"){
                if(textPanel.visible){saveText();if(textPanel.visible)return}
                appService.chooseRectangleColor(overlay,toolbarState.color,selectedId);return
            }
            else if(name==="strokeStyle" || name==="strokeWidth" || name==="color"){
                if(propertyMode===4){
                    applyTextStyle("color",value)
                }else if(propertyMode===0)setRectangleStyle(name==="color"?"strokeColor":name,value)
                else if(propertyMode===3){
                    const key=name==="color"?"strokeColor":name
                    if(selectedId){const m=Object.assign({},selectedData);m[key]=value;annotations.update(selectedId,m)}
                    else {const m=Object.assign({},arrowDefaults);m[key]=value;arrowDefaults=m}
                    ink.requestPaint()
                }
            }
            else if(name==="fontPixels" || name==="bold"){
                applyTextStyle(name,value)
            }
            Qt.callLater(syncToolbar)
            if(visible){requestActivate();if(textPanel.visible)textInput.forceActiveFocus();else focusCanvas()}
        }
        Connections {target:inspectionToolbar;function onAction(name,value){overlay.nativeAction(name,value)}}
        Item {
            id:textPanel
            objectName:"annotationTextEditor"
            property int editId:0
            property real anchorX:0
            property real anchorY:0
            visible:false;z:4
            x:Math.max(0,Math.min(anchorX,overlay.width-width))
            y:Math.max(0,Math.min(anchorY,inspectionBar.y-height))
            width:Math.min(overlay.width,Math.max(textInput.font.pixelSize*2,textInput.contentWidth+textInput.leftPadding+textInput.rightPadding))
            height:textInput.contentHeight+textInput.topPadding+textInput.bottomPadding
            D.TextArea {
                id:textInput
                objectName:"annotationTextInput"
                anchors.fill:parent
                // Annotation text is edited on the frozen image, with the native editor owning input and focus.
                background:null
                wrapMode:TextEdit.NoWrap
                textFormat:TextEdit.PlainText
                font.pixelSize:overlay.editFontPixels
                font.bold:overlay.editBold
                color:overlay.editTextColor.length?overlay.editTextColor:overlay.strokeColor
            }
        }
        property bool colorSampling: false
        property color colorBeforeSampling: "white"
        function finishColorSampling(accept,x,y){
            if(!colorSampling)return
            const draft=accept?capture.sample(x,y):colorBeforeSampling
            customColor.color=draft
            customColor.open()
            colorSampling=false
        }
        Dcc.DccColorDialog {
            id: customColor
            objectName: "rectangleColorDialog"
            parent: QQC.Overlay.overlay
            anchors.centerIn: parent
            popupType: QQC.Popup.Item
            width: 274; height: 322
            modal: true; focus: true
            palette: main.palette
            closePolicy: QQC.Popup.CloseOnEscape
            onSampleRequested: {
                overlay.colorBeforeSampling=color
                overlay.colorSampling=true
                close()
                colorSampleArea.forceActiveFocus()
            }
            onAccepted: appService.finishRectangleColor(true,color)
            onRejected: appService.finishRectangleColor(false,color)
            onClosed: if(!overlay.colorSampling)appService.finishRectangleColor(false,color)
        }
        MouseArea {
            id: colorSampleArea
            objectName: "customColorSampleArea"
            anchors.fill: parent
            z: 10
            visible: overlay.colorSampling
            enabled: visible
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: Qt.CrossCursor
            onVisibleChanged: if(visible)appService.setCanvasCursor(this,true,Qt.CrossCursor)
            onPositionChanged: {overlay.pointerX=mouseX;overlay.pointerY=mouseY}
            onClicked: mouse => overlay.finishColorSampling(mouse.button===Qt.LeftButton,mouse.x,mouse.y)
            Keys.onEscapePressed: event => {overlay.finishColorSampling(false,0,0);event.accepted=true}
        }
        Connections {
            target:appService
            function onRectangleColorRequested(initial){overlay.requestActivate();customColor.color=initial;customColor.open();customColor.forceActiveFocus()}
            function onColorDialogVisibleChanged(){if(overlay.visible && !appService.colorDialogVisible && !overlay.savingImage){overlay.requestActivate();overlay.focusCanvas()}}
            function onRectangleColorSelected(objectId,color){
                if(!overlay.inspection || overlay.invalidated)return
                if(objectId){
                    const m=annotations.marks.find(m=>m.id===objectId)
                    if(m)annotations.update(objectId,Object.assign({},m,m.mode===4?{color:color.toString()}:{strokeColor:color.toString()}))
                }else if(overlay.propertyMode===4)overlay.applyTextStyle("color",color.toString())
                else if(overlay.propertyMode===3)overlay.arrowDefaults=Object.assign({},overlay.arrowDefaults,{strokeColor:color.toString()})
                else overlay.rectangleDefaults=Object.assign({},overlay.rectangleDefaults,{strokeColor:color.toString()})
                ink.requestPaint()
            }
            function onDiscardDecision(discard){
                if(discard)overlay.finishInspection()
                else {overlay.pendingExit="";if(!overlay.visible){main.show();main.requestActivate();return}overlay.requestActivate();if(textPanel.visible)textInput.forceActiveFocus();else overlay.focusCanvas()}
            }
        }
        Shortcut {
            sequence: "Esc"; context: Qt.ApplicationShortcut
            enabled: overlay.visible && appService.colorDialogVisible
            onActivated: {
                if(overlay.colorSampling)overlay.finishColorSampling(false,0,0)
                else customColor.reject()
            }
        }
        Shortcut {sequence:"Esc";enabled:textPanel.visible && !appService.discardDialogVisible && !appService.colorDialogVisible && !overlay.savingImage;onActivated:{textPanel.visible=false;overlay.notice="已取消文字编辑。";overlay.focusCanvas()}}
        Shortcut {sequence:"Ctrl+S";enabled:overlay.inspection && overlay.canvasKeys;onActivated:overlay.saveImage()}
        Shortcut {sequence:"Ctrl+Z";enabled:overlay.inspection && overlay.canvasKeys;onActivated:overlay.historyStep(false)}
        Shortcut {sequence:"Ctrl+Shift+Z";enabled:overlay.inspection && overlay.canvasKeys;onActivated:overlay.historyStep(true)}
        Shortcut {sequence:"Delete";enabled:overlay.inspection && overlay.canvasKeys;onActivated:overlay.deleteSelected()}
        Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; enabled: overlay.visible && !textPanel.visible && !appService.discardDialogVisible && !appService.colorDialogVisible && !overlay.savingImage && !(context.visible || inspectionToolbar.menuVisible); onActivated: overlay.requestLeave("") }
        Shortcut { sequence: "Return"; enabled: overlay.canvasKeys && !overlay.inspection && overlay.hasResult; onActivated: overlay.keep() }
        Shortcut { sequence: "Ctrl+C"; enabled: overlay.canvasKeys && (overlay.hasResult || overlay.inspection && overlay.tool===6); onActivated: overlay.nativeAction("copyValue",null) }
        Shortcut { sequence: "H"; enabled: overlay.canvasKeys; onActivated: overlay.hideReadout=!overlay.hideReadout }
        Shortcut { sequence: "Left"; enabled: overlay.canvasKeys; onActivated: overlay.nudge(-1,0) }
        Shortcut { sequence: "Right"; enabled: overlay.canvasKeys; onActivated: overlay.nudge(1,0) }
        Shortcut { sequence: "Up"; enabled: overlay.canvasKeys; onActivated: overlay.nudge(0,-1) }
        Shortcut { sequence: "Down"; enabled: overlay.canvasKeys; onActivated: overlay.nudge(0,1) }
    }
    Connections { target: main; function onPaletteChanged() { ink.requestPaint() } }
}
