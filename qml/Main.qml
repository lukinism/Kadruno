import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 1080
    height: 700
    minimumWidth: 760
    minimumHeight: 560
    visible: true
    title: "Kadruno — Video & Audio Downloader"
    readonly property bool nativeWindowFrame: Qt.platform.os === "osx"
    flags: nativeWindowFrame ? Qt.Window | Qt.WindowFullscreenButtonHint
                             : Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    readonly property bool dark: backend.darkTheme
    readonly property color surface: dark ? "#111522" : "#f2f4fb"
    readonly property color panel: dark ? "#1c2233" : "#ffffff"
    readonly property color chrome: dark ? "#181d2b" : "#ffffff"
    readonly property color field: dark ? "#232b3e" : "#ffffff"
    readonly property color stroke: dark ? "#39445b" : "#cdd5e5"
    readonly property color muted: dark ? "#b1bdd3" : "#52617b"
    readonly property color ink: dark ? "#f3f5ff" : "#1c2540"
    readonly property color secondary: dark ? "#d6dff3" : "#394967"
    readonly property color accent: dark ? "#a6a0ff" : "#5846d5"
    readonly property color line: dark ? "#2c354b" : "#dce2ee"
    readonly property color faint: dark ? "#202739" : "#e9edf6"
    readonly property color disabledInk: dark ? "#8f9cb5" : "#687792"
    readonly property color hover: dark ? "#343e58" : "#e9e9ff"
    readonly property color inset: dark ? "#303a52" : "#e4e9f6"
    readonly property color strongLine: dark ? "#5c6986" : "#99a9c5"
    readonly property color popup: dark ? "#1e2638" : "#ffffff"
    readonly property color action: dark ? "#273048" : "#f9faff"
    readonly property color accentSoft: dark ? "#332f60" : "#e9e6ff"
    readonly property color accentHover: dark ? "#464077" : "#dad5ff"
    readonly property color accentLine: dark ? "#655fa4" : "#bab1ff"
    readonly property color accentInk: dark ? "#d7d3ff" : "#4735af"
    readonly property color dangerInk: dark ? "#ffa9b7" : "#af2445"
    readonly property color dangerSoft: dark ? "#512c40" : "#ffe3ea"
    readonly property color dangerLine: dark ? "#81475d" : "#f1b5c5"
    readonly property color warning: dark ? "#f7c479" : "#92510c"
    readonly property color success: dark ? "#6de3b4" : "#087352"
    readonly property color topWash: dark ? "#1a2035" : "#eceffd"
    readonly property color bottomWash: dark ? "#101421" : "#f6f7fc"
    readonly property color primary: dark ? "#6954e3" : "#5a45d6"
    readonly property color primaryTop: dark ? "#7964f1" : "#715bea"
    readonly property color primaryHover: dark ? "#7862ef" : "#6751df"
    readonly property color primaryHoverTop: dark ? "#8975fb" : "#7c66f5"

    font.family: Qt.platform.os === "osx" ? ".AppleSystemUIFont" : "Segoe UI Variable"
    property bool russianMissing: false
    property string importMessage: ""
    property int queuePageStart: -1
    property string contextTaskId: ""
    property string contextTaskTitle: ""
    property string contextTaskState: ""
    property string deleteTaskId: ""
    property string deleteTaskTitle: ""

    palette.window: surface
    palette.windowText: window.ink
    palette.base: field
    palette.text: window.ink
    palette.button: field
    palette.buttonText: window.ink
    palette.disabled.buttonText: disabledInk
    palette.disabled.text: disabledInk
    palette.placeholderText: disabledInk
    palette.highlight: primary
    palette.highlightedText: "#ffffff"

    readonly property string updateNames: [installer.ytState === "update" ? "yt-dlp" : "",
                                            installer.ffState === "update" ? "FFmpeg" : ""].filter(name => name.length).join(qsTranslate("UI"," и "))
    property string dismissedApp: ""
    readonly property bool appAvailable: installer.appState === "update"
    readonly property bool showAppUpdate: appAvailable && dismissedApp !== installer.appRelease
    readonly property string releaseUrl: "https://github.com/lukinism/Kadruno/releases/tag/" + installer.appRelease
    function openAppRelease() {
        if (appAvailable && backend.openInBrowser(releaseUrl)) dismissedApp=installer.appRelease
    }
    property string dismissedYt: "-"
    property string dismissedFf: "-"
    readonly property bool unseenUpdate: (installer.ytState === "update" && dismissedYt !== installer.ytRelease) ||
                                         (installer.ffState === "update" && dismissedFf !== installer.ffRelease)
    function dismissUpdates() {
        if (installer.ytState === "update") dismissedYt=installer.ytRelease
        if (installer.ffState === "update") dismissedFf=installer.ffRelease
    }
    function toolButtonText(state, installed) {
        if (!installed) return qsTranslate("UI","Скачать")
        if (state === "checking") return qsTranslate("UI","Проверка…")
        return state === "current" ? qsTranslate("UI","Обновлено") : qsTranslate("UI","Обновить")
    }

    function changeLanguage(choice) {
        const controls=[qualityChoice,fpsChoice,formatChoice,videoRate,audioChoice,audioCodec,audioRate,channelQuality]
        const selected=controls.map(c => c.currentIndex)
        switchingLanguage=true
        backend.language=choice
        controls.forEach((c,i) => { if (selected[i]>=0 && selected[i]<c.count) c.currentIndex=selected[i] })
        switchingLanguage=false
    }
    property bool switchingLanguage: false
    function qualityName(height) {
        const names={720:"HD",1080:"Full HD",1440:"QHD",2160:"4K",4320:"8K"}
        if (!height) return qsTranslate("UI","Не указана")
        return height+"p"+(names[height] ? " · "+names[height] : "")
    }
    function containerName(ext) {
        return ext.toLowerCase()==="webm" ? "WebM" : ext.toUpperCase()
    }
    function trackName(f) {
        const language=backend.uiLanguage==="ru" ? f.languageRu : f.languageEn
        const role=({original:qsTranslate("UI","Оригинал"),dub:qsTranslate("UI","Дубляж"),
                     auto:qsTranslate("UI","Автодубляж"),description:qsTranslate("UI","Аудиоописание")})[f.role]
        return [language || qsTranslate("UI","Язык не указан"),role,f.trackName,channelLabel(f.channels)].filter(Boolean).join(" · ")
    }
    function channelLabel(n) {
        if (n===1) return qsTranslate("UI","Моно")
        if (n===2) return qsTranslate("UI","Стерео")
        return n>2 ? n+qsTranslate("UI"," кан.") : ""
    }
    function codecOptions(group) {
        const groups=[]
        for (const f of group?.streams || []) {
            const key=f.codec
            let entry=groups.find(g => g.value===key)
            if (!entry) {
                entry={label:key || qsTranslate("UI","Не указан"),value:key,streams:[]}
                groups.push(entry)
            }
            entry.streams.push(f)
        }
        return groups.length ? groups : [{label:"—",value:"",streams:[]}]
    }
    function qualityOptions() {
        const result=[]
        const seen={}
        for (const f of backend.videoFormats) {
            if (!seen[f.height]) {
                seen[f.height]=true
                result.push({label: qualityName(f.height), value: f.height})
            }
        }
        return result.length ? result : [{label:qsTranslate("UI","После анализа ссылки"),value:-1}]
    }
    function fpsOptions() {
        const result=[]
        const seen={}
        for (const f of backend.videoFormats) {
            if (f.height === qualityChoice.currentValue && !seen[f.fps]) {
                seen[f.fps]=true
                result.push({label:f.fps > 0 ? qsTranslate("UI","%1 кадров/с").arg(f.fps) : qsTranslate("UI","Не указана"),value:f.fps})
            }
        }
        return result.length ? result : [{label:"—",value:-1}]
    }
    // The backend orders each group by descending bitrate. Keep the exact
    // stream ID even when two streams have the same displayed rate.
    function streamGroups(formats, video) {
        const groups=[]
        for (const f of formats) {
            if (video && (f.height !== qualityChoice.currentValue || f.fps !== fpsChoice.currentValue)) continue
            const key=JSON.stringify([f.ext,video ? f.codec : "",f.range,f.hasAudio,
                                      f.audioCodec,f.language,f.role,f.trackName,f.channels])
            const label=video ? [containerName(f.ext),f.codec || qsTranslate("UI","Неизвестный формат"),f.range==="SDR" ? "" : f.range,
                                 f.hasAudio ? (f.audioCodec || qsTranslate("UI","Со звуком")) : qsTranslate("UI","Звук отдельно"),
                                 f.hasAudio ? (backend.uiLanguage==="ru" ? f.languageRu : f.languageEn) : "",
                                 f.hasAudio && f.channels ? channelLabel(f.channels) : ""]
                                .filter(Boolean).join(" · ") : trackName(f)
            let group=groups.find(g => g.key === key)
            if (!group) {
                group={key:key,label:label,value:f.id,streams:[],originalRussian:f.originalRussian}
                groups.push(group)
            }
            group.streams.push(f)
        }
        return groups.length ? groups : [{label:video ? "—" : qsTranslate("UI","Дорожки не найдены"),value:"",streams:[]}]
    }
    function rateLabel(kbps) {
        if (!(kbps>0)) return qsTranslate("UI","Не указан")
        if (kbps>=1000) return Number((kbps/1000).toFixed(3)).toString().replace(".",backend.uiLanguage==="ru" ? "," : ".")+qsTranslate("UI"," Мбит/с")
        return Number(kbps.toFixed(1)).toString().replace(".",backend.uiLanguage==="ru" ? "," : ".")+qsTranslate("UI"," Кбит/с")
    }
    function rateOptions(group) {
        const streams=group?.streams || []
        if (!streams.length) return [{label:"—",value:""}]
        const best=streams[0]
        const automatic=best.bitrate>0 ? qsTranslate("UI","Авто · ")+rateLabel(best.bitrate) : qsTranslate("UI","Авто")
        const result=[{label:automatic,value:"",stream:best}]
        if (streams.length===1) return result
        const labels=streams.map(f => rateLabel(f.bitrate))
        streams.forEach((f,i) => {
            const duplicate=labels.indexOf(labels[i])!==labels.lastIndexOf(labels[i])
            const label=labels[i]+(duplicate ? " · "+qsTranslate("UI","Вариант %1").arg(i+1) : "")
            result.push({label:label,value:f.id,stream:f})
        })
        return result
    }
    function currentVideo() {
        return videoRate.model?.[videoRate.currentIndex]?.stream || null
    }
    readonly property bool audioSourceOnly: !backend.videoFormats.length && backend.audioFormats.length > 0
    property string outputMode: "both"
    property var exportOptions: ({})
    onOutputModeChanged: exportOptions=Object.assign({},exportOptions,{format:"",rate:0})
    Connections {
        target: backend
        function onVideoChanged() { window.exportOptions={} }
    }
    function exportSummary(options,includeFormat) {
        if (!options) return ""
        const parts=[]
        if (includeFormat && options.format)
            parts.push(containerName(options.format)+(options.rate ? " "+rateLabel(options.rate) : ""))
        if (options.clip) parts.push(options.from+" – "+options.to)
        if (options.subtitle) {
            const lang=options.subtitle.split(":")[1]
            const kind=options.subtitle.startsWith("auto:") ? qsTranslate("UI","Авто")+" " : ""
            parts.push(kind+lang+" "+(options.subFormat==="original" ? qsTranslate("UI","Субтитры") : options.subFormat.toUpperCase()))
        }
        if (options.cover)
            parts.push(qsTranslate("UI","Обложка")+(options.cover==="original" ? "" : " "+options.cover.toUpperCase()))
        return parts.join("   ·   ")
    }
    function taskPercentage(t) {
        if (t.state==="Загрузка" && t.exportOptions?.clip) {
            if (!t.clipElapsed) return "…"
            if (t.progress<1) return "<1%"
        }
        return Math.round(t.progress || 0)+"%"
    }
    function clipStatus(t) {
        if (t.processing) return qsTranslate("UI","Обработка")
        if (!t.clipElapsed) return qsTranslate("UI","Подготовка фрагмента…")
        return [qsTranslate("UI","Фрагмент %1").arg(taskPercentage(t)),
                t.clipElapsed+" / "+t.duration, t.clipBytes>=1024 ? formatSize(t.clipBytes) : ""]
                .filter(Boolean).join("   ·   ")
    }
    function taskSummary(t) {
        const options=t.exportOptions
        const result=[]
        if (!options?.extrasOnly) {
            if (t.audioOnly) result.push(qsTranslate("UI","Только аудио"))
            else {
                if (t.videoOnly) result.push(qsTranslate("UI","Без звука"))
                result.push(stateLabel(t.quality) || qsTranslate("UI","Видео"))
            }
            result.push(containerName(t.ext || "") || qsTranslate("UI","Авто"))
            if (t.audioOnly && t.audioRate) result.push(rateLabel(t.audioRate))
            if (!t.audioOnly && t.fps) result.push(qsTranslate("UI","%1 кадров/с").arg(t.fps))
        }
        result.push(exportSummary(options,false))
        if (t.state==="Загрузка" && t.processing) result.push(qsTranslate("UI","Обработка"))
        else if (t.state==="Загрузка" && options?.clip && !t.clipElapsed)
            result.push(qsTranslate("UI","Подготовка фрагмента…"))
        else result.push(stateLabel(t.state))
        return result.filter(Boolean).join("   ·   ")
    }
    readonly property bool audioOnly: audioSourceOnly || outputMode==="audio"
    readonly property bool videoOnly: !audioSourceOnly && outputMode==="video"
    readonly property bool stripAudio: videoOnly && !!currentVideo()?.hasAudio
    readonly property bool extractAudio: audioOnly && !backend.audioFormats.length && backend.audioSources.length > 0
    readonly property bool integratedAudio: !audioOnly && !videoOnly && !!currentVideo()?.hasAudio
    function audioOptions() {
        if (!backend.audioFormats.length && audioOnly && backend.videoFormats.length) return streamGroups(backend.audioSources,false)
        if (!backend.videoFormats.length && !audioSourceOnly) return [{label:qsTranslate("UI","После анализа ссылки"),value:""}]
        if (integratedAudio) {
            const f=currentVideo()
            return [{label:[qsTranslate("UI","Встроенная дорожка"),f.language ? trackName(f) : "",f.audioCodec].filter(Boolean).join(" · "),value:""}]
        }
        return streamGroups(backend.audioFormats,false)
    }
    function currentAudio() {
        return audioRate.model?.[audioRate.currentIndex]?.stream || null
    }
    function analyzeInput() {
        if (backend.isCollectionUrl(urlInput.text)) channelPopup.open()
        else backend.analyze(urlInput.text)
    }
    function estimatedSize() {
        const v=currentVideo()
        const a=currentAudio()
        const size=videoOnly ? v?.bytes : audioOnly ? (extractAudio ? 0 : a?.bytes)
                             : v?.bytes && (v.hasAudio || a?.bytes) ? v.bytes+(v.hasAudio ? 0 : a.bytes) : 0
        return formatSize(size)
    }
    function formatSize(size) {
        if (!size) return qsTranslate("UI","Размер неизвестен")
        const unit=size>=1e9 ? 1e9 : size>=1e6 ? 1e6 : 1e3
        return "≈ "+(size/unit).toLocaleString(Qt.locale(backend.uiLanguage),"f",unit===1e9 ? 2 : 1)
               +(unit===1e9 ? qsTranslate("UI"," ГБ") : unit===1e6 ? qsTranslate("UI"," МБ") : qsTranslate("UI"," КБ"))
    }
    function pickRussian() {
        russianMissing=false
        if (videoOnly || !preferRussian.checked || integratedAudio || (!audioOnly && !currentVideo()) || !audioChoice.model.length) return
        for (let i=0; i<audioChoice.model.length; ++i) {
            if (audioChoice.model[i].originalRussian) {
                audioChoice.currentIndex=i
                return
            }
        }
        russianMissing=true
    }
    function stateLabel(state) {
        switch (state) {
        case "Готово": return qsTranslate("UI","Готово")
        case "Загрузка": return qsTranslate("UI","Загрузка")
        case "В очереди": return qsTranslate("UI","В очереди")
        case "Приостановлено": return qsTranslate("UI","Приостановлено")
        case "Ошибка": return qsTranslate("UI","Ошибка")
        case "Отменено": return qsTranslate("UI","Отменено")
        case "Максимум": return qsTranslate("UI","Максимум")
        default: return state
        }
    }
    function activeCount() {
        let count=0
        for (const task of backend.tasks)
            if (task.state === "Загрузка" || task.state === "В очереди") ++count
        return count
    }
    function resumableCount() {
        let count=0
        for (const task of backend.tasks)
            if (task.state === "Приостановлено" || task.state === "Отменено" || task.state === "Ошибка") ++count
        return count
    }
    function pausedCount() {
        let count=0
        for (const task of backend.tasks)
            if (task.state === "Приостановлено") ++count
        return count
    }
    function historyCount() {
        let count=0
        for (const task of backend.tasks)
            if (task.state === "Готово" || task.state === "Ошибка" || task.state === "Отменено") ++count
        return count
    }
    function queueStartIndex() {
        const tasks=backend.tasks
        if (queuePageStart >= 0) return Math.min(queuePageStart, Math.max(0,tasks.length-1))
        for (let i=0; i<tasks.length; ++i)
            if (tasks[i].state === "Загрузка" || tasks[i].state === "В очереди")
                return Math.max(0,i-5)
        return Math.max(0,tasks.length-100)
    }
    function queueItems() {
        const tasks=backend.tasks
        const start=queueStartIndex()
        const result=[]
        for (let i=start; i<Math.min(tasks.length,start+100); ++i)
            result.push({task:tasks[i],queueIndex:i})
        return result
    }

    component StyledCheckBox: CheckBox {
        id: optionBox
        opacity: enabled ? 1 : 0.65
        spacing: 8
        indicator: Rectangle {
            implicitWidth: 18; implicitHeight: 18
            x: 0; y: (optionBox.height - height) / 2
            radius: 5
            color: optionBox.checked ? window.primary : window.popup
            border.color: optionBox.visualFocus ? window.accent : optionBox.checked ? window.primary : window.strongLine
            UiIcon {
                anchors.centerIn: parent; width: 15; height: 15
                name: "check"; weight: 3; tint: "white"
                visible: optionBox.checked
            }
        }
        contentItem: Text {
            text: optionBox.text; color: window.muted
            font: optionBox.font
            leftPadding: optionBox.indicator.width + optionBox.spacing
            verticalAlignment: Text.AlignVCenter
        }
    }

    component DialogButton: Button {
        id: dialogAction
        font.pixelSize: 13
        horizontalPadding: 13
        implicitHeight: 35
        palette.buttonText: window.secondary
        background: Rectangle {
            radius: 9
            color: dialogAction.hovered && dialogAction.enabled ? window.hover : window.faint
            border.color: dialogAction.visualFocus ? window.accent : window.line
        }
    }

    component QueueActionButton: Button {
        id: actionButton
        property string iconName: ""
        property bool danger: false
        implicitWidth: contentItem.implicitWidth + 22
        implicitHeight: 34
        font.pixelSize: 12
        contentItem: RowLayout {
            spacing: 7
            UiIcon {
                name: actionButton.iconName
                Layout.preferredWidth: 16; Layout.preferredHeight: 16
                tint: !actionButton.enabled ? window.disabledInk : actionButton.danger ? window.dangerInk : window.secondary
            }
            Label {
                text: actionButton.text
                font.pixelSize: 12; font.weight: Font.DemiBold
                color: !actionButton.enabled ? window.disabledInk : actionButton.danger ? window.dangerInk : window.secondary
            }
        }
        background: Rectangle {
            radius: 9
            color: !actionButton.enabled ? window.faint : actionButton.hovered ?
                (actionButton.danger ? window.dangerSoft : window.hover) : window.action
            border.color: !actionButton.enabled ? window.line : actionButton.danger ? window.dangerLine : window.stroke
        }
    }

    component StyledCombo: ComboBox {
        id: combo
        implicitHeight: 44
        textRole: "label"
        valueRole: "value"
        font.pixelSize: 15
        leftPadding: 12
        rightPadding: 36
        enabled: true
        background: Rectangle {
            radius: 11
            color: combo.enabled ? (combo.pressed ? window.inset : combo.hovered ? window.hover : window.field) : window.faint
            border.width: 1
            border.color: combo.activeFocus || combo.popup.visible ? window.accent : combo.hovered && combo.enabled ? window.strongLine : window.stroke
            Behavior on color { ColorAnimation { duration: 120 } }
            Behavior on border.color { ColorAnimation { duration: 120 } }
        }
        contentItem: Text {
            text: combo.displayText
            color: combo.enabled ? window.ink : window.disabledInk
            font: combo.font
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        indicator: Item {
            x: combo.width - width
            width: 44
            height: combo.height
            UiIcon {
                name: "chevron-down"
                anchors.centerIn: parent
                tint: combo.enabled ? (combo.hovered || combo.activeFocus ? window.secondary : window.muted) : window.disabledInk
                rotation: combo.popup.visible ? 180 : 0
            }
        }
        delegate: ItemDelegate {
            id: optionDelegate
            required property var modelData
            required property int index
            width: combo.width
            height: 36
            text: modelData.label || ""
            font.pixelSize: 14
            palette.text: window.ink
            background: Rectangle { radius: 7; color: optionDelegate.hovered ? window.hover : "transparent" }
        }
        popup: Popup {
            y: combo.height + 5
            width: combo.width
            implicitHeight: Math.min(contentItem.implicitHeight + 8, 300)
            padding: 4
            background: Rectangle { radius: 12; color: window.popup; border.color: window.stroke }
            contentItem: ListView {
                clip: true
                implicitHeight: contentHeight
                model: combo.popup.visible ? combo.delegateModel : null
                currentIndex: combo.highlightedIndex
                ScrollIndicator.vertical: ScrollIndicator { }
            }
        }
    }

    background: Rectangle {
        radius: 16
        border.width: 1
        border.color: window.stroke
        gradient: Gradient {
            GradientStop { position: 0; color: window.topWash }
            GradientStop { position: 0.35; color: window.surface }
            GradientStop { position: 1; color: window.bottomWash }
        }
    }

    function toggleMaximized() {
        if (visibility === Window.Maximized) showNormal()
        else showMaximized()
    }

    // Cover the native window edges, including the custom header and footer.
    Item {
        id: resizeFrame
        parent: window.contentItem.parent
        anchors.fill: parent
        z: 10
        visible: !window.nativeWindowFrame && window.visibility === Window.Windowed
        readonly property int edge: 6
        readonly property int corner: 14
        Repeater {
            model: [Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge,
                    Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge,
                    Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge]
            delegate: MouseArea {
                required property int modelData
                objectName: "resizeEdge" + modelData
                readonly property bool horizontal: !!(modelData & (Qt.LeftEdge | Qt.RightEdge))
                readonly property bool vertical: !!(modelData & (Qt.TopEdge | Qt.BottomEdge))
                readonly property bool atRight: !!(modelData & Qt.RightEdge)
                readonly property bool atBottom: !!(modelData & Qt.BottomEdge)
                width: !horizontal ? parent.width - 2*resizeFrame.corner
                                   : vertical ? resizeFrame.corner : resizeFrame.edge
                height: !vertical ? parent.height - 2*resizeFrame.corner
                                  : horizontal ? resizeFrame.corner : resizeFrame.edge
                x: atRight ? parent.width-width : horizontal ? 0 : resizeFrame.corner
                y: atBottom ? parent.height-height : vertical ? 0 : resizeFrame.corner
                cursorShape: !horizontal ? Qt.SizeVerCursor : !vertical ? Qt.SizeHorCursor
                             : atRight === atBottom ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
                onPressed: mouse => { mouse.accepted = window.startSystemResize(modelData) }
            }
        }
    }

    header: Rectangle {
        implicitHeight: 66
        color: window.chrome
        border.color: window.line
        Item {
            anchors.fill: parent
            enabled: !window.nativeWindowFrame
            DragHandler {
                target: null
                onActiveChanged: if (active) window.startSystemMove()
            }
            TapHandler { onDoubleTapped: window.toggleMaximized() }
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 28
            anchors.rightMargin: 18
            spacing: 13
            Image {
                source: "Kadruno.png"
                Layout.preferredWidth: 44; Layout.preferredHeight: 44
                mipmap: true
            }
            Column {
                spacing: 0
                Label { text: "Kadruno"; font.pixelSize: 22; font.bold: true; color: window.ink }
                Label { text: "Video & Audio Downloader"; font.pixelSize: 12; font.italic: true; color: window.muted }
            }
            Item { Layout.fillWidth: true }
            Button {
                id: themeSwitch
                Layout.preferredWidth: 76; Layout.preferredHeight: 36
                Accessible.name: window.dark ? qsTranslate("UI","Включить светлую тему") : qsTranslate("UI","Включить тёмную тему")
                ToolTip.visible: hovered
                ToolTip.delay: 550
                ToolTip.text: Accessible.name
                onClicked: backend.darkTheme = !window.dark
                background: Rectangle {
                    radius: height/2
                    color: window.faint
                    border.color: themeSwitch.visualFocus ? window.accent : themeSwitch.hovered ? window.strongLine : window.stroke
                    Rectangle {
                        x: window.dark ? 39 : 4; y: 4
                        width: 33; height: 28; radius: 14
                        color: window.dark ? window.primary : window.panel
                        border.color: window.dark ? window.primaryTop : window.stroke
                        Behavior on x { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }
                    }
                    UiIcon { x: 11; y: 9; width: 18; height: 18; name: "sun"; tint: window.dark ? window.muted : window.accent }
                    UiIcon { x: 46; y: 9; width: 18; height: 18; name: "moon"; tint: window.dark ? "white" : window.muted }
                }
            }
            Button {
                id: settingsButton
                Accessible.name: qsTranslate("UI","Настройки")
                contentItem: UiIcon {
                    name: "settings"
                    size: 20; tint: settingsButton.hovered ? window.accent : window.secondary
                }
                Layout.preferredWidth: 36; Layout.preferredHeight: 34
                background: Rectangle { color: settingsButton.hovered ? window.hover : "transparent"; radius: 9 }
                onClicked: settingsPopup.open()
                Rectangle {
                    anchors.top: parent.top; anchors.right: parent.right
                    width: 9; height: 9; radius: 5; color: window.accent
                    visible: window.appAvailable || window.updateNames.length > 0
                }
                ToolTip.visible: hovered; ToolTip.text: qsTranslate("UI","Настройки")
            }
            Button {
                id: minimizeButton
                visible: !window.nativeWindowFrame
                Accessible.name: qsTranslate("UI","Свернуть")
                contentItem: UiIcon {
                    name: "minus"
                    size: 18; tint: minimizeButton.hovered ? window.ink : window.secondary
                }
                Layout.preferredWidth: 36; Layout.preferredHeight: 34
                background: Rectangle { color: minimizeButton.hovered ? window.hover : "transparent"; radius: 9 }
                onClicked: window.showMinimized()
            }
            Button {
                id: maximizeButton
                visible: !window.nativeWindowFrame
                Accessible.name: window.visibility === Window.Maximized ? qsTranslate("UI","Восстановить") : qsTranslate("UI","Развернуть")
                contentItem: UiIcon {
                    name: window.visibility === Window.Maximized ? "copy" : "square"
                    size: 15; tint: maximizeButton.hovered ? window.ink : window.secondary
                }
                Layout.preferredWidth: 36; Layout.preferredHeight: 34
                background: Rectangle { color: maximizeButton.hovered ? window.hover : "transparent"; radius: 9 }
                onClicked: window.toggleMaximized()
            }
            Button {
                id: closeButton
                visible: !window.nativeWindowFrame
                Accessible.name: qsTranslate("UI","Закрыть")
                contentItem: UiIcon {
                    name: "x"
                    size: 19; tint: closeButton.hovered ? window.dangerInk : window.secondary
                }
                Layout.preferredWidth: 36; Layout.preferredHeight: 34
                background: Rectangle { color: closeButton.hovered ? window.dangerSoft : "transparent"; radius: 9 }
                onClicked: window.close()
            }
        }
    }

    footer: Rectangle {
        id: statusBar
        readonly property var clip: backend.tasks.find(t => t.state==="Загрузка" && t.exportOptions?.clip)
        implicitHeight: 48
        color: window.chrome
        border.color: window.line
        Rectangle {
            visible: !!statusBar.clip && !backend.queuePaused
            height: 2; color: window.accent
            width: parent.width*(statusBar.clip?.progress || 0)/100
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 28
            anchors.rightMargin: 28
            spacing: 16
            UiIcon { name: "layers"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; tint: window.muted }
            Label { text: qsTranslate("UI","Активных задач: ") + window.activeCount(); color: window.muted; font.pixelSize: 12 }
            Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 20; color: window.line }
            Rectangle { Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4; color: backend.queuePaused ? window.warning : window.activeCount() > 0 ? window.warning : window.success }
            Label {
                id: footerStatus
                Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                text: backend.queuePaused ? qsTranslate("UI","Загрузки на паузе")
                      : statusBar.clip ? window.clipStatus(statusBar.clip)
                      : window.activeCount() > 0 ? qsTranslate("UI","Идёт загрузка") : qsTranslate("UI","Готово к загрузке")
                color: statusBar.clip ? window.accentInk : window.muted; font.pixelSize: 12
            }
            Label { text: backend.analyzing ? qsTranslate("UI","Анализ ссылки…") : ""; color: window.muted }
            Label { visible: backend.channelScanning; text: qsTranslate("UI","Получаем список…"); color: window.muted }
        }
    }

    ScrollView {
        id: viewport
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            width: Math.max(0, viewport.availableWidth - 56)
            x: 28
            spacing: 11
            Item { Layout.preferredHeight: 3 }

            RowLayout {
                Layout.fillWidth: true
                UiIcon { name: "link"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; tint: window.muted }
                Label { text: qsTranslate("UI","Ссылка"); color: window.muted; font.pixelSize: 15; Layout.fillWidth: true }
                StyledCheckBox {
                    id: videoOnlyToggle
                    text: qsTranslate("UI","Видео без звука")
                    font.pixelSize: 14
                    enabled: !window.audioSourceOnly
                    checked: window.videoOnly
                    Layout.rightMargin: 8
                    onToggled: { window.outputMode=checked ? "video" : "both"; Qt.callLater(window.pickRussian) }
                }
                StyledCheckBox {
                    id: audioOnlyToggle
                    text: qsTranslate("UI","Только аудио")
                    font.pixelSize: 14
                    Layout.rightMargin: 12
                    checked: window.audioOnly
                    enabled: !window.audioSourceOnly
                    onToggled: { window.outputMode=checked ? "audio" : "both"; Qt.callLater(window.pickRussian) }
                }
                Button {
                    id: channelButton
                    text: qsTranslate("UI","Канал или плейлист")
                    enabled: urlInput.text.length > 0
                    Layout.preferredWidth: 144; Layout.preferredHeight: 32
                    font.pixelSize: 12; font.bold: true
                    contentItem: Text {
                        text: channelButton.text; font: channelButton.font
                        color: channelButton.enabled ? window.secondary : window.disabledInk
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 9
                        color: channelButton.hovered && channelButton.enabled ? window.hover : window.field
                        border.color: window.stroke
                    }
                    onClicked: channelPopup.open()
                }
                Button {
                    id: analyzeButton
                    text: backend.analyzing ? qsTranslate("UI","Анализ…") : qsTranslate("UI","Анализировать")
                    enabled: urlInput.text.length > 0 && !backend.analyzing
                    Layout.preferredWidth: 128; Layout.preferredHeight: 32
                    font.pixelSize: 12; font.bold: true
                    contentItem: Text {
                        text: analyzeButton.text
                        color: analyzeButton.enabled ? window.accentInk : window.disabledInk
                        font: analyzeButton.font
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 9
                        color: analyzeButton.enabled ? (analyzeButton.hovered ? window.accentHover : window.accentSoft) : window.faint
                        border.color: analyzeButton.enabled ? window.accentLine : window.stroke
                        Behavior on color { ColorAnimation { duration: 120 } }
                    }
                    onClicked: window.analyzeInput()
                }
            }
            Item {
                Layout.fillWidth: true; Layout.preferredHeight: 46
                TextField {
                    id: urlInput
                    anchors.fill: parent
                    leftPadding: 16; rightPadding: 52
                    font.pixelSize: 16
                    selectByMouse: true
                    placeholderText: "https://www.youtube.com/watch?v=…"
                    placeholderTextColor: window.disabledInk
                    color: window.ink
                    background: Rectangle {
                        radius: 11; color: window.field
                        border.width: 1
                        border.color: urlInput.activeFocus ? window.accent : urlInput.hovered ? window.strongLine : window.stroke
                        Behavior on border.color { ColorAnimation { duration: 120 } }
                    }
                    onAccepted: window.analyzeInput()
                }
                Button {
                    id: pasteButton
                    Accessible.name: qsTranslate("UI","Вставить из буфера")
                    anchors.right: parent.right; anchors.rightMargin: 7; anchors.verticalCenter: parent.verticalCenter
                    width: 38; height: 34
                    contentItem: UiIcon { name: "clipboard-paste"; tint: pasteButton.hovered ? window.accent : window.secondary }
                    background: Rectangle { color: pasteButton.hovered ? window.hover : window.inset; radius: 9 }
                    onClicked: { urlInput.text=backend.pasteUrl(); if (urlInput.text.length) window.analyzeInput() }
                    ToolTip.visible: hovered; ToolTip.text: qsTranslate("UI","Вставить из буфера")
                }
            }
            RowLayout {
                visible: backend.error.length > 0
                Layout.fillWidth: true
                Label {
                    text: backend.error; textFormat: Text.PlainText
                    color: window.dangerInk; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                DialogButton {
                    id: browserButton
                    visible: !!backend.browserUrl && backend.browserUrl === urlInput.text.trim()
                    text: qsTranslate("UI","Открыть в браузере")
                    onClicked: if (!backend.openInBrowser(backend.browserUrl)) browserWarning.open()
                    ToolTip {
                        id: browserWarning
                        timeout: 3500
                        text: qsTranslate("UI","Не удалось открыть ссылку. Проверьте браузер по умолчанию.")
                    }
                }
            }
            Rectangle {
                visible: !!backend.video.title
                Layout.fillWidth: true; Layout.preferredHeight: visible ? 86 : 0
                radius: 13; color: window.panel
                border.color: window.line
                RowLayout {
                    anchors.fill: parent; anchors.margins: 8; spacing: 12
                    Rectangle {
                        Layout.preferredWidth: 116; Layout.preferredHeight: 68
                        radius: 9; color: window.inset; clip: true
                        Image {
                            id: analyzedThumbnail
                            anchors.fill: parent
                            source: backend.video.thumbnail || ""
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            sourceSize.width: 320; sourceSize.height: 180
                        }
                        UiIcon { anchors.centerIn: parent; visible: analyzedThumbnail.status !== Image.Ready; name: "circle-play"; tint: window.muted; size: 26; width: size; height: size }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 4
                        Label { Layout.fillWidth: true; text: backend.video.title || ""; color: window.ink; font.pixelSize: 14; elide: Text.ElideRight }
                        Label { Layout.fillWidth: true; text: (backend.video.uploader || "") + "   ·   " + (backend.video.duration || ""); color: window.muted; font.pixelSize: 12; elide: Text.ElideRight }
                    }
                }
            }
            Item { Layout.preferredHeight: 2 }

            GridLayout {
                id: videoControls
                visible: !window.audioOnly
                columns: window.width>=980 ? 4 : 2
                Layout.fillWidth: true; columnSpacing: 18; rowSpacing: 8
                ColumnLayout {
                    Layout.fillWidth: true; Layout.preferredWidth: 178; spacing: 6
                    RowLayout {
                        spacing: 8
                        UiIcon { name: "monitor"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; tint: window.muted }
                        Label { text: qsTranslate("UI","Качество"); color: window.muted; font.pixelSize: 15 }
                    }
                    StyledCombo { id: qualityChoice; Layout.fillWidth: true; model: window.qualityOptions(); enabled: backend.videoFormats.length > 0 }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.preferredWidth: 147; spacing: 6
                    RowLayout {
                        spacing: 8
                        UiIcon { name: "film"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; tint: window.muted }
                        Label { text: qsTranslate("UI","Частота"); color: window.muted; font.pixelSize: 15 }
                    }
                    StyledCombo { id: fpsChoice; Layout.fillWidth: true; model: window.fpsOptions(); enabled: backend.videoFormats.length > 0 }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.preferredWidth: 300; spacing: 6
                    RowLayout {
                        spacing: 8
                        UiIcon { name: "file-play"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; tint: window.muted }
                        Label { text: qsTranslate("UI","Формат"); color: window.muted; font.pixelSize: 15 }
                    }
                    StyledCombo { id: formatChoice; Layout.fillWidth: true; model: window.streamGroups(backend.videoFormats,true); onModelChanged: currentIndex=0; enabled: backend.videoFormats.length > 0 }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.preferredWidth: 245; spacing: 6
                    RowLayout {
                        spacing: 8
                        UiIcon { name: "gauge"; tint: window.muted }
                        Label { text: qsTranslate("UI","Битрейт видео"); color: window.muted; font.pixelSize: 15 }
                    }
                    StyledCombo {
                        id: videoRate
                        Layout.fillWidth: true
                        model: window.rateOptions(formatChoice.model?.[formatChoice.currentIndex])
                        enabled: count>1
                        onModelChanged: currentIndex=0
                    }
                }
            }
            Item { Layout.preferredHeight: 1 }

            GridLayout {
                id: audioControls
                visible: !window.videoOnly
                columns: window.width>=900 ? 3 : 2
                Layout.fillWidth: true; columnSpacing: 14; rowSpacing: 8
                ColumnLayout {
                    Layout.columnSpan: audioControls.columns===2 ? 2 : 1
                    Layout.fillWidth: true; Layout.preferredWidth: 440; spacing: 6
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        UiIcon { name: "music"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; tint: window.muted }
                        Label { text: qsTranslate("UI","Аудиодорожка"); color: window.muted; font.pixelSize: 15 }
                        Item { Layout.fillWidth: true }
                        StyledCheckBox {
                            id: preferRussian
                            text: qsTranslate("UI","Предпочитать русский оригинал")
                            font.pixelSize: 12
                            enabled: !window.integratedAudio
                            onCheckedChanged: window.pickRussian()
                        }
                    }
                    StyledCombo {
                        id: audioChoice
                        Layout.fillWidth: true
                        model: window.audioOptions()
                        enabled: window.audioOnly ? backend.audioSources.length > 0 : !!window.currentVideo() && !window.integratedAudio && backend.audioFormats.length > 0
                        onModelChanged: { currentIndex=0; if (!window.switchingLanguage) Qt.callLater(window.pickRussian) }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.preferredWidth: 147; spacing: 6
                    RowLayout {
                        Layout.preferredHeight: preferRussian.implicitHeight
                        spacing: 8
                        UiIcon { name: "audio-waveform"; tint: window.muted }
                        Label { text: qsTranslate("UI","Кодек"); color: window.muted; font.pixelSize: 15 }
                    }
                    StyledCombo {
                        id: audioCodec
                        Layout.fillWidth: true
                        model: window.integratedAudio
                               ? [{label:window.currentVideo()?.audioCodec || "—",value:""}]
                               : window.codecOptions(audioChoice.model?.[audioChoice.currentIndex])
                        enabled: count>1
                        onModelChanged: currentIndex=0
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.preferredWidth: 218; spacing: 6
                    RowLayout {
                        Layout.preferredHeight: preferRussian.implicitHeight
                        spacing: 8
                        UiIcon { name: "audio-lines"; tint: window.muted }
                        Label { text: qsTranslate("UI","Битрейт аудио"); color: window.muted; font.pixelSize: 15 }
                    }
                    StyledCombo {
                        id: audioRate
                        Layout.fillWidth: true
                        model: window.integratedAudio
                               ? [{label:window.rateLabel(window.currentVideo()?.audioRate),value:""}]
                               : window.rateOptions(audioCodec.model?.[audioCodec.currentIndex])
                        enabled: count>1
                        onModelChanged: currentIndex=0
                    }
                }
            }
            Label {
                visible: !window.videoOnly && window.russianMissing
                text: qsTranslate("UI","Оригинальная русская дорожка не найдена. Снимите предпочтение и выберите доступную дорожку.")
                color: window.warning; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
            Item { Layout.preferredHeight: 1 }

            RowLayout {
                spacing: 8
                UiIcon { name: "folder"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; tint: window.muted }
                Label { text: qsTranslate("UI","Папка сохранения"); color: window.muted; font.pixelSize: 15 }
                Item { Layout.fillWidth: true }
                QueueActionButton {
                    id: exportButton
                    iconName: "settings"
                    text: qsTranslate("UI","Параметры загрузки")
                    enabled: !!backend.video.sourceUrl && urlInput.text.trim()===backend.video.sourceUrl && !backend.analyzing
                    onClicked: exportPopup.open()
                    ToolTip.visible: hovered
                    ToolTip.text: qsTranslate("UI","Конвертация, субтитры, обложка и фрагмент")
                }
                Label {
                    id: estimatedSizeLabel
                    visible: !window.exportOptions.clip && !window.exportOptions.format &&
                             (window.audioOnly ? !!window.currentAudio() && !window.extractAudio : !!window.currentVideo() && !window.stripAudio)
                    text: window.estimatedSize()
                    color: window.accentInk; font.pixelSize: 14; font.weight: Font.DemiBold
                }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 18
                Item {
                    Layout.fillWidth: true; Layout.preferredHeight: 46
                    Rectangle { anchors.fill: parent; radius: 11; color: window.field; border.width: 1; border.color: window.stroke }
                    Label {
                        anchors.left: parent.left; anchors.leftMargin: 16; anchors.right: folderButton.left; anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: backend.downloadFolder; font.pixelSize: 15; color: window.ink; elide: Text.ElideMiddle
                    }
                    Button {
                        id: folderButton
                    Accessible.name: qsTranslate("UI","Выбрать папку")
                        anchors.right: parent.right; anchors.rightMargin: 7; anchors.verticalCenter: parent.verticalCenter
                        width: 40; height: 34
                        contentItem: UiIcon {
                            name: "folder-open"
                            tint: folderButton.hovered ? window.accent : window.secondary
                        }
                        background: Rectangle { radius: 9; color: folderButton.hovered ? window.hover : window.inset }
                        onClicked: backend.chooseFolder()
                        ToolTip.visible: hovered; ToolTip.text: qsTranslate("UI","Выбрать папку")
                    }
                }
                Button {
                    id: downloadButton
                    Layout.preferredWidth: 190; Layout.preferredHeight: 48
                    text: window.videoOnly ? qsTranslate("UI","Скачать видео") : window.audioOnly ? qsTranslate("UI","Скачать аудио") : qsTranslate("UI","Скачать")
                    font.pixelSize: 16; font.bold: true
                    enabled: urlInput.text.trim() === backend.video.sourceUrl && (window.videoOnly
                             ? !!window.currentVideo() && (!window.stripAudio || !!backend.resolvedFFmpegPath)
                             : window.audioOnly
                             ? !!window.currentAudio() && !window.russianMissing && (!window.extractAudio || !!backend.resolvedFFmpegPath)
                             : !!window.currentVideo() && (window.integratedAudio || (!window.russianMissing && !!window.currentAudio())))
                    palette.buttonText: "white"
                    contentItem: Item {
                        opacity: downloadButton.enabled ? 1 : 0.9
                        Row {
                            anchors.centerIn: parent
                            spacing: 8
                            UiIcon { name: window.videoOnly ? "volume-x" : "download"; width: 20; height: 20; tint: "#ffffff" }
                            Text { text: downloadButton.text; font: downloadButton.font; color: "#ffffff"; height: 20; verticalAlignment: Text.AlignVCenter }
                        }
                    }
                    background: Rectangle {
                        radius: 11
                        opacity: downloadButton.enabled ? 1 : 0.7
                        gradient: Gradient {
                            GradientStop { position: 0; color: downloadButton.hovered ? window.primaryHoverTop : window.primaryTop }
                            GradientStop { position: 1; color: downloadButton.hovered ? window.primaryHover : window.primary }
                        }
                    }
                    onClicked: backend.enqueue(window.audioOnly ? "" : window.currentVideo().id,
                                               window.videoOnly || window.integratedAudio ? "" : window.currentAudio().id,
                                               window.videoOnly,window.exportOptions)
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: window.audioOnly ? !!backend.video.sourceUrl : !!window.currentVideo()
                readonly property string summary: window.exportSummary(window.exportOptions,true)
                text: summary || (window.videoOnly
                      ? !window.stripAudio ? qsTranslate("UI","Будет загружен только видеопоток.")
                        : backend.resolvedFFmpegPath ? qsTranslate("UI","FFmpeg удалит звук без перекодирования видео. Формат файла — %1.").arg(window.currentVideo().ext.toLowerCase()==="mkv" ? "MP4" : "MKV")
                        : qsTranslate("UI","Чтобы убрать звук, установите FFmpeg и ffprobe в настройках.")
                      : window.audioOnly
                      ? !window.currentAudio() ? qsTranslate("UI","Дорожки не найдены")
                      : window.extractAudio ? (backend.resolvedFFmpegPath
                          ? qsTranslate("UI","Звук встроен в видео. Kadruno загрузит видео, извлечёт звук через FFmpeg и удалит временный файл.")
                          : qsTranslate("UI","Для извлечения звука установите FFmpeg и ffprobe в настройках."))
                      : [window.containerName(window.currentAudio().container || ""),qsTranslate("UI","Только звук без перекодирования.")].filter(Boolean).join("  ·  ")
                      : qsTranslate("UI","Итоговый контейнер зависит от совместимости видео и аудио. Другой формат можно выбрать в параметрах загрузки."))
                color: summary ? window.accentInk : window.muted; font.pixelSize: summary ? 13 : 11
            }
            Item { Layout.preferredHeight: 3 }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: window.line }

            GridLayout {
                columns: window.width >= 970 ? 2 : 1
                Layout.fillWidth: true
                rowSpacing: 8; columnSpacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    RowLayout {
                        spacing: 9
                        UiIcon { name: "list-video"; Layout.preferredWidth: 20; Layout.preferredHeight: 20; tint: window.ink }
                        Label { text: qsTranslate("UI","Очередь загрузок"); color: window.ink; font.pixelSize: 19; font.bold: true }
                    }
                    Item { Layout.fillWidth: true }
                    QueueActionButton {
                        id: importButton
                        text: qsTranslate("UI","Импорт TXT")
                        iconName: "file-input"
                        onClicked: window.importMessage=backend.importUrls()
                    }
                }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    spacing: 8
                    QueueActionButton {
                        text: qsTranslate("UI","Остановить все")
                        iconName: "pause"
                        enabled: !backend.queuePaused && window.activeCount() > 0
                        onClicked: backend.stopAll()
                    }
                    QueueActionButton {
                        text: qsTranslate("UI","Продолжить все")
                        iconName: "play"
                        enabled: backend.queuePaused || window.resumableCount() > 0
                        onClicked: backend.resumeAll()
                    }
                    QueueActionButton {
                        id: clearHistoryButton
                        text: qsTranslate("UI","Удалить историю")
                        iconName: "trash-2"
                        danger: true
                        enabled: clearHistoryPopup.history > 0 || clearHistoryPopup.paused > 0
                        onClicked: clearHistoryPopup.open()
                    }
                }
            }
            Label { visible: importMessage.length > 0; text: importMessage; color: window.muted }

            Rectangle {
                visible: backend.tasks.length === 0
                Layout.fillWidth: true; Layout.preferredHeight: 78
                radius: 13; color: window.panel; border.color: window.line
                Column {
                    anchors.centerIn: parent; spacing: 7
                    Label { anchors.horizontalCenter: parent.horizontalCenter; text: qsTranslate("UI","Очередь пока пуста"); color: window.ink; font.pixelSize: 15 }
                    Label { anchors.horizontalCenter: parent.horizontalCenter; text: qsTranslate("UI","После анализа выберите параметры и нажмите «Скачать»"); color: window.muted; font.pixelSize: 12 }
                }
            }
            Repeater {
                model: window.queueItems()
                delegate: Rectangle {
                    id: taskCard
                    required property var modelData
                    readonly property bool activeClip: !!modelData.task.exportOptions?.clip && modelData.task.state==="Загрузка"
                    readonly property bool preparing: activeClip && !modelData.task.clipElapsed && !modelData.task.processing
                    Layout.fillWidth: true
                    Layout.preferredHeight: modelData.task.error ? 112 : 90
                    radius: 13; color: window.panel
                    border.color: window.line
                    clip: true
                    ColumnLayout {
                        anchors.fill: parent; spacing: 0
                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: taskCard.modelData.task.error ? 112 : 90
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 12
                                spacing: 16
                                Rectangle {
                                    Layout.preferredWidth: 112; Layout.preferredHeight: 66
                                    radius: 9; color: window.inset; clip: true
                                    Image {
                                        id: queueThumbnail
                                        anchors.fill: parent
                                        source: taskCard.modelData.task.thumbnail || ""
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                        sourceSize.width: 320; sourceSize.height: 180
                                    }
                                    UiIcon { anchors.centerIn: parent; visible: queueThumbnail.status !== Image.Ready; name: taskCard.modelData.task.audioOnly ? "music" : taskCard.modelData.task.videoOnly ? "volume-x" : "circle-play"; tint: window.muted; size: 24; width: size; height: size }
                                    Label {
                                        visible: !!taskCard.modelData.task.duration
                                        anchors.right: parent.right; anchors.rightMargin: 5
                                        anchors.bottom: parent.bottom; anchors.bottomMargin: 5
                                        text: taskCard.modelData.task.duration || ""; color: "white"; font.pixelSize: 11
                                        background: Rectangle { color: "#b8000000"; radius: 4 }
                                    }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true; spacing: 5
                                    Label {
                                        Layout.fillWidth: true; elide: Text.ElideRight
                                        text: taskCard.modelData.task.title || taskCard.modelData.task.url
                                        color: window.ink; font.pixelSize: 15
                                    }
                                    Label {
                                        Layout.fillWidth: true; elide: Text.ElideMiddle
                                        text: window.taskSummary(taskCard.modelData.task)
                                        ToolTip.visible: summaryHover.hovered && truncated
                                        ToolTip.text: text
                                        HoverHandler { id: summaryHover }
                                        color: window.muted; font.pixelSize: 12
                                    }
                                    Item { Layout.preferredHeight: 2 }
                                    ProgressBar {
                                        id: taskProgress
                                        Layout.fillWidth: true; Layout.preferredHeight: 7
                                        from: 0; to: 100; value: taskCard.modelData.task.progress || 0
                                        background: Rectangle { radius: 4; color: window.inset }
                                        contentItem: Item {
                                            implicitHeight: 7
                                            Rectangle {
                                                objectName: "taskProgressFill"
                                                visible: !taskCard.preparing
                                                width: parent.width * taskProgress.position
                                                height: parent.height
                                                radius: 4
                                                color: window.accent
                                            }
                                            Rectangle {
                                                visible: taskCard.preparing
                                                width: parent.width*0.24; height: parent.height
                                                radius: 4; color: window.accent
                                                SequentialAnimation on x {
                                                    running: taskCard.preparing
                                                    loops: Animation.Infinite
                                                    NumberAnimation { to: taskProgress.availableWidth*0.76; duration: 950; easing.type: Easing.InOutSine }
                                                    NumberAnimation { to: 0; duration: 950; easing.type: Easing.InOutSine }
                                                }
                                            }
                                        }
                                    }
                                    Label {
                                        visible: !!taskCard.modelData.task.error
                                        text: taskCard.modelData.task.error || ""; color: window.dangerInk
                                        Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 11
                                    }
                                }
                                ColumnLayout {
                                    spacing: 3; Layout.preferredWidth: taskCard.activeClip ? 122 : 88
                                    Label {
                                        Layout.alignment: Qt.AlignRight
                                        text: window.taskPercentage(taskCard.modelData.task)
                                        color: window.muted; font.pixelSize: 15
                                    }
                                    Label {
                                        Layout.alignment: Qt.AlignRight
                                        visible: taskCard.activeClip && !!taskCard.modelData.task.clipElapsed
                                        text: (taskCard.modelData.task.clipElapsed || "")+" / "+(taskCard.modelData.task.duration || "")
                                        color: window.secondary; font.pixelSize: 11
                                    }
                                    Label {
                                        Layout.alignment: Qt.AlignRight
                                        text: taskCard.activeClip && taskCard.modelData.task.clipBytes>=1024
                                              ? window.formatSize(taskCard.modelData.task.clipBytes)
                                              : taskCard.modelData.task.speed || ""
                                        color: window.muted; font.pixelSize: 11
                                    }
                                }
                            }
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.RightButton
                        onClicked: mouse => {
                            window.contextTaskId = taskCard.modelData.task.id
                            window.contextTaskTitle = taskCard.modelData.task.title || taskCard.modelData.task.url
                            window.contextTaskState = taskCard.modelData.task.state
                            const point = taskCard.mapToItem(window.contentItem, mouse.x, mouse.y)
                            taskContextMenu.x = Math.max(8, Math.min(point.x, window.width - taskContextMenu.width - 8))
                            taskContextMenu.y = Math.max(8, Math.min(point.y, window.height - taskContextMenu.height - 8))
                            taskContextMenu.open()
                        }
                    }
                }
            }
            RowLayout {
                visible: backend.tasks.length > 100
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true; color: window.muted; font.pixelSize: 12
                    text: qsTranslate("UI","Показаны ") + (window.queueStartIndex()+1) + "–" +
                          Math.min(backend.tasks.length,window.queueStartIndex()+100) + qsTranslate("UI"," из ") + backend.tasks.length
                }
                Button { text: qsTranslate("UI","Ранее"); enabled: window.queueStartIndex()>0; onClicked: window.queuePageStart=Math.max(0,window.queueStartIndex()-100) }
                Button { text: qsTranslate("UI","К текущей"); visible: window.queuePageStart>=0; onClicked: window.queuePageStart=-1 }
                Button { text: qsTranslate("UI","Далее"); enabled: window.queueStartIndex()+100<backend.tasks.length; onClicked: window.queuePageStart=window.queueStartIndex()+100 }
            }
            Item { Layout.preferredHeight: 10 }
        }
    }

    Menu {
        id: taskContextMenu
        parent: window.contentItem
        width: 208
        height: 98
        padding: 6
        modal: false
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            radius: 10
            color: window.popup
            border.color: window.strongLine
        }
        MenuItem {
            id: taskToggleAction
            height: 38
            readonly property bool canPause: window.contextTaskState === "Загрузка" || window.contextTaskState === "В очереди"
            text: canPause ? qsTranslate("UI","Остановить") : qsTranslate("UI","Продолжить")
            enabled: window.contextTaskState !== "Готово"
            contentItem: RowLayout {
                spacing: 10
                UiIcon {
                    name: taskToggleAction.canPause ? "pause" : "play"
                    Layout.preferredWidth: 18; Layout.preferredHeight: 18
                    tint: taskToggleAction.enabled ? window.secondary : window.disabledInk
                }
                Label { text: taskToggleAction.text; color: taskToggleAction.enabled ? window.ink : window.disabledInk; font.pixelSize: 13 }
                Item { Layout.fillWidth: true }
            }
            background: Rectangle { radius: 6; color: taskToggleAction.highlighted ? window.hover : "transparent" }
            onTriggered: {
                if (canPause) backend.pauseTask(window.contextTaskId)
                else backend.resumeTask(window.contextTaskId)
            }
        }
        MenuSeparator {
            height: 10
            contentItem: Rectangle { height: 1; color: window.line; anchors.verticalCenter: parent.verticalCenter }
        }
        MenuItem {
            id: taskDeleteAction
            height: 38
            text: qsTranslate("UI","Удалить")
            contentItem: RowLayout {
                spacing: 10
                UiIcon { name: "trash-2"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; tint: window.dangerInk }
                Label { text: taskDeleteAction.text; color: window.dangerInk; font.pixelSize: 13 }
                Item { Layout.fillWidth: true }
            }
            background: Rectangle { radius: 6; color: taskDeleteAction.highlighted ? window.dangerSoft : "transparent" }
            onTriggered: {
                window.deleteTaskId = window.contextTaskId
                window.deleteTaskTitle = window.contextTaskTitle
                deleteTaskPopup.open()
            }
        }
    }

    Popup {
        id: deleteTaskPopup
        x: (window.width - width) / 2
        y: (window.height - height) / 2
        width: Math.min(430, window.width - 48)
        height: 218
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { radius: 16; color: window.popup; border.color: window.strongLine }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 20; spacing: 12
            Label { text: qsTranslate("UI","Удалить задачу?"); font.pixelSize: 18; font.bold: true; color: window.ink }
            Label {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: window.deleteTaskTitle
                elide: Text.ElideRight; maximumLineCount: 2
                color: window.secondary; font.pixelSize: 13
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTranslate("UI","Загрузка остановится, запись исчезнет из очереди. Скачанные файлы останутся на диске.")
                color: window.muted; font.pixelSize: 12
            }
            Item { Layout.fillHeight: true }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                Item { Layout.fillWidth: true }
                DialogButton { text: qsTranslate("UI","Отмена"); onClicked: deleteTaskPopup.close() }
                Button {
                    id: confirmDeleteTask
                    palette.buttonText: "white"
                    text: qsTranslate("UI","Удалить")
                    onClicked: {
                        backend.removeTask(window.deleteTaskId)
                        deleteTaskPopup.close()
                    }
                    background: Rectangle { radius: 9; color: confirmDeleteTask.hovered ? "#965162" : "#784454" }
                }
            }
        }
    }

    Popup {
        id: clearHistoryPopup
        readonly property int history: window.historyCount()
        readonly property int paused: window.pausedCount()
        readonly property int selected: history + (includePaused.checked ? paused : 0)
        property var files: []
        function refreshFiles() {
            files = deleteFromDisk.checked ? backend.historyFiles(includePaused.checked) : []
        }
        onAboutToShow: {
            deleteFromDisk.checked=false
            includePaused.checked=false
            files=[]
        }
        x: (window.width - width) / 2
        y: (window.height - height) / 2
        width: Math.min(460, window.width - 48)
        height: deleteFromDisk.checked ? 394 : 306
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { radius: 16; color: window.popup; border.color: window.strongLine }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 20; spacing: 12
            Label { text: qsTranslate("UI","Удалить историю загрузок?"); font.pixelSize: 18; font.bold: true; color: window.ink }
            Label {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: clearHistoryPopup.history > 0
                      ? qsTranslate("UI","Завершённые, отменённые и неудачные загрузки будут удалены из истории (") + clearHistoryPopup.history + ")."
                      : qsTranslate("UI","История пуста. Можно удалить приостановленные загрузки из очереди.")
                color: window.muted; font.pixelSize: 13
            }
            StyledCheckBox {
                id: includePaused
                onToggled: clearHistoryPopup.refreshFiles()
                enabled: clearHistoryPopup.paused > 0
                text: qsTranslate("UI","Удалить и приостановленные загрузки (") + clearHistoryPopup.paused + ")"
                font.pixelSize: 14
            }
            StyledCheckBox {
                id: deleteFromDisk
                text: qsTranslate("UI","Удалить с диска")
                font.pixelSize: 14
                onToggled: clearHistoryPopup.refreshFiles()
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: !deleteFromDisk.checked ? qsTranslate("UI","Файлы на диске сохранятся.")
                    : clearHistoryPopup.files.length
                      ? qsTranslate("UI","В корзину будут перемещены только файлы из списка (") + clearHistoryPopup.files.length + ")."
                      : qsTranslate("UI","Нет подтверждённых файлов. Удалятся только записи. У старых загрузок пути не сохранялись.")
                color: deleteFromDisk.checked ? window.warning : window.muted
                font.pixelSize: 13
            }
            ListView {
                visible: deleteFromDisk.checked && count > 0
                Layout.fillWidth: true; Layout.preferredHeight: 65
                clip: true
                model: clearHistoryPopup.files
                ScrollBar.vertical: ScrollBar {}
                delegate: Label {
                    required property string modelData
                    width: ListView.view.width - 16
                    text: modelData; textFormat: Text.PlainText
                    color: window.secondary; font.pixelSize: 12
                    elide: Text.ElideMiddle
                    height: 21
                    HoverHandler { id: fileHover }
                    ToolTip.visible: fileHover.hovered
                    ToolTip.text: modelData
                }
            }
            Item { Layout.fillHeight: true }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                Item { Layout.fillWidth: true }
                DialogButton { text: qsTranslate("UI","Отмена"); onClicked: clearHistoryPopup.close() }
                Button {
                    id: confirmClearHistory
                    palette.buttonText: "white"
                    text: qsTranslate("UI","Удалить (") + clearHistoryPopup.selected + ")"
                    enabled: clearHistoryPopup.selected > 0
                    Layout.preferredHeight: 35; horizontalPadding: 16
                    onClicked: { backend.clearHistory(includePaused.checked, deleteFromDisk.checked ? clearHistoryPopup.files : []); clearHistoryPopup.close() }
                    background: Rectangle { radius: 9; color: !confirmClearHistory.enabled ? window.inset : confirmClearHistory.hovered ? "#965162" : "#784454" }
                }
            }
        }
    }

    component ExportLabel: Label {
        color: window.muted; font.pixelSize: 13
    }
    component ExportCombo: StyledCombo {
        Layout.fillWidth: true; Layout.preferredHeight: 39; Layout.minimumWidth: 0
        font.pixelSize: 14
        delegate: ItemDelegate {
            required property var modelData
            required property int index
            width: ListView.view.width
            height: 36
            contentItem: Text {
                text: modelData.label; textFormat: Text.PlainText
                elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter
                color: window.ink; font.pixelSize: 14
            }
            background: Rectangle { radius: 7; color: parent.hovered ? window.hover : window.field }
        }
        function select(value) {
            currentIndex=Math.max(0,model.findIndex(entry => entry.value===value))
        }
    }

    Popup {
        id: exportPopup
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(640,window.width-40); height: Math.min(486,window.height-30)
        padding: 22; modal: true; focus: true
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { radius: 16; color: window.popup; border.color: window.strongLine }
        readonly property bool hasTracks: (backend.video.subtitles || []).length>0
        readonly property bool hasCover: !!backend.video.thumbnail
        readonly property bool hasExtras: !!subtitleChoice.currentValue || !!coverChoice.currentValue
        readonly property bool extraConversion: (!!subtitleChoice.currentValue && subtitleFormat.currentValue!=="original") ||
                                                (!!coverChoice.currentValue && coverChoice.currentValue!=="original")
        readonly property bool needsTools: extraConversion || !!outputFormat.currentValue || clipToggle.checked
        readonly property var range: visible && clipToggle.checked ? backend.clipRange(clipFrom.text,clipTo.text) : ({})
        readonly property string problem: range.error || (needsTools && !backend.resolvedFFmpegPath
            ? qsTranslate("UI","Для этих параметров установите FFmpeg и ffprobe в настройках.") : "")
        function timeText(value) {
            const s=Math.round(value)
            return [Math.floor(s/3600),Math.floor(s/60)%60,s%60].map(n=>String(n).padStart(2,"0")).join(":")
        }
        function restore(o) {
            outputFormat.select(o.format || "")
            mp3Rate.select(o.rate || 192)
            subtitleChoice.select(o.subtitle || "")
            subtitleFormat.select(o.subFormat || (backend.resolvedFFmpegPath ? "srt" : "original"))
            coverChoice.select(o.cover || "")
            clipToggle.checked=!!o.clip
            clipFrom.text=o.from || "00:00:00"
            clipTo.text=o.to || (backend.video.clipLimit ? backend.video.duration : "")
        }
        function options(only) {
            const clip=!only && clipToggle.checked
            return {format:only ? "" : outputFormat.currentValue,
                    rate:!only && outputFormat.currentValue==="mp3" ? mp3Rate.currentValue : 0,
                    clip:clip, from:clip ? clipFrom.text.trim() : "", to:clip ? clipTo.text.trim() : "",
                    subtitle:subtitleChoice.currentValue, subFormat:subtitleChoice.currentValue ? subtitleFormat.currentValue : "",
                    cover:coverChoice.currentValue, extrasOnly:only}
        }
        onAboutToShow: restore(window.exportOptions)
        ColumnLayout {
            anchors.fill: parent; spacing: 10
            RowLayout {
                Layout.fillWidth: true; spacing: 12
                Rectangle {
                    Layout.preferredWidth: 42; Layout.preferredHeight: 42
                    radius: 12; color: window.accentSoft
                    UiIcon { anchors.centerIn: parent; name: "settings"; size: 23; tint: window.accentInk }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label {
                        text: qsTranslate("UI","Параметры загрузки")
                        font.pixelSize: 20; font.bold: true; color: window.ink
                    }
                    ExportLabel {
                        Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                        text: backend.video.title || backend.video.sourceUrl || ""
                    }
                }
                DialogButton {
                    text: qsTranslate("UI","Сбросить")
                    onClicked: exportPopup.restore({})
                }
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: window.line }
            GridLayout {
                Layout.fillWidth: true; columns: 3; columnSpacing: 12; rowSpacing: 10
                ExportLabel { text: window.audioOnly ? qsTranslate("UI","Формат аудио") : qsTranslate("UI","Формат видео") }
                ExportCombo {
                    id: outputFormat
                    Layout.columnSpan: currentValue==="mp3" ? 1 : 2
                    model: [{label:qsTranslate("UI","Исходный формат"),value:""}].concat(
                        (window.audioOnly ? ["mp3","m4a","opus","wav","flac"] : ["mp4","mkv","webm"])
                        .map(f => ({label:window.containerName(f),value:f})))
                }
                ExportCombo {
                    id: mp3Rate
                    visible: outputFormat.currentValue==="mp3"
                    Layout.preferredWidth: 148
                    model: [128,192,256,320].map(r => ({label:window.rateLabel(r),value:r}))
                    Accessible.name: qsTranslate("UI","Битрейт MP3")
                }
                ExportLabel { text: qsTranslate("UI","Субтитры") }
                ExportCombo {
                    id: subtitleChoice
                    enabled: exportPopup.hasTracks
                    Layout.preferredWidth: 295
                    model: [{label:exportPopup.hasTracks ? qsTranslate("UI","Не скачивать") : qsTranslate("UI","Субтитров нет"),value:""}]
                        .concat((backend.video.subtitles || []).map(s => ({
                            label:s.name+(s.automatic ? qsTranslate("UI"," · авто") : ""),value:s.value})))
                }
                ExportCombo {
                    id: subtitleFormat
                    enabled: !!subtitleChoice.currentValue
                    Layout.preferredWidth: 148
                    model: [{label:"SRT",value:"srt"},{label:"VTT",value:"vtt"},
                            {label:qsTranslate("UI","Оригинал"),value:"original"}]
                }
                ExportLabel { text: qsTranslate("UI","Обложка") }
                ExportCombo {
                    id: coverChoice
                    enabled: exportPopup.hasCover
                    Layout.columnSpan: 2
                    model: [{label:exportPopup.hasCover ? qsTranslate("UI","Не скачивать") : qsTranslate("UI","Обложки нет"),value:""},
                            {label:qsTranslate("UI","Исходный формат"),value:"original"},{label:"JPG",value:"jpg"},{label:"PNG",value:"png"}]
                }
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: window.line }
            RowLayout {
                Layout.fillWidth: true
                StyledCheckBox {
                    id: clipToggle
                    text: qsTranslate("UI","Скачать фрагмент")
                    enabled: backend.video.clipLimit>0
                    font.pixelSize: 14; font.weight: Font.DemiBold
                }
                Item { Layout.fillWidth: true }
                ExportLabel {
                    text: !clipToggle.enabled ? qsTranslate("UI","Нужна запись с известной длительностью")
                          : exportPopup.range.duration ? qsTranslate("UI","Длительность %1").arg(exportPopup.range.duration)
                          : backend.video.duration || ""
                    color: clipToggle.checked ? window.accentInk : window.muted
                }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 12
                enabled: clipToggle.checked
                ExportLabel { id: startTimeLabel; text: qsTranslate("UI","Начало") }
                ChannelDateField {
                    id: clipFrom; placeholderText: "00:00:00"
                    Accessible.name: startTimeLabel.text
                    Layout.fillWidth: true; Layout.preferredHeight: 38
                    maximumLength: 14
                }
                ExportLabel { id: endTimeLabel; text: qsTranslate("UI","Конец") }
                ChannelDateField {
                    id: clipTo; placeholderText: "00:00:00"
                    Accessible.name: endTimeLabel.text
                    Layout.fillWidth: true; Layout.preferredHeight: 38
                    maximumLength: 14
                }
            }
            RangeSlider {
                id: clipSlider
                Layout.fillWidth: true; Layout.preferredHeight: 24
                enabled: clipToggle.checked && !!exportPopup.range.duration
                padding: 0; from: 0; to: Math.max(1,backend.video.clipLimit || 1)
                stepSize: 1; snapMode: RangeSlider.SnapAlways
                first.value: enabled ? exportPopup.range.start : 0
                second.value: enabled ? exportPopup.range.end : to
                first.onMoved: {
                    clipFrom.text=exportPopup.timeText(Math.min(first.value,second.value-1))
                    if (first.value>=second.value) setValues(second.value-1,second.value)
                }
                second.onMoved: {
                    clipTo.text=exportPopup.timeText(Math.max(second.value,first.value+1))
                    if (second.value<=first.value) setValues(first.value,first.value+1)
                }
                background: Rectangle {
                    x: 8; y: (clipSlider.height-height)/2
                    width: clipSlider.width-16; height: 5; radius: 2.5; color: window.inset
                    Rectangle {
                        visible: clipSlider.enabled
                        x: parent.width*clipSlider.first.position
                        width: parent.width*(clipSlider.second.position-clipSlider.first.position)
                        height: parent.height; radius: 2.5; color: window.accent
                    }
                }
                first.handle: Rectangle {
                    x: clipSlider.first.position*(clipSlider.width-width)
                    y: (clipSlider.height-height)/2
                    implicitWidth: 16; implicitHeight: 16; radius: 8
                    color: clipSlider.enabled ? window.primary : window.strongLine
                    border.color: activeFocus ? window.ink : window.popup; border.width: 2
                }
                second.handle: Rectangle {
                    x: clipSlider.second.position*(clipSlider.width-width)
                    y: (clipSlider.height-height)/2
                    implicitWidth: 16; implicitHeight: 16; radius: 8
                    color: clipSlider.enabled ? window.primary : window.strongLine
                    border.color: activeFocus ? window.ink : window.popup; border.width: 2
                }
            }
            ExportLabel {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                font.pixelSize: 12; color: exportPopup.problem ? window.dangerInk : window.muted
                text: exportPopup.problem || (clipToggle.checked && subtitleChoice.currentValue
                      ? qsTranslate("UI","Субтитры сохранятся для всей записи с исходными отметками времени.")
                      : clipToggle.checked ? qsTranslate("UI","Задайте начало и конец в секундах, ММ:СС или ЧЧ:ММ:СС.")
                      : window.audioOnly ? qsTranslate("UI","При конвертации FFmpeg обработает выбранную аудиодорожку.")
                      : qsTranslate("UI","Для MP3 и других аудиоформатов выберите «Только аудио» в главном окне."))
            }
            Item { Layout.fillHeight: true }
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                DialogButton {
                    id: extrasButton
                    visible: exportPopup.hasExtras
                    text: subtitleChoice.currentValue && coverChoice.currentValue ? qsTranslate("UI","Только субтитры и обложка")
                        : subtitleChoice.currentValue ? qsTranslate("UI","Только субтитры") : qsTranslate("UI","Только обложка")
                    enabled: !exportPopup.extraConversion || !!backend.resolvedFFmpegPath
                    onClicked: {
                        backend.enqueue("","",false,exportPopup.options(true))
                        exportPopup.close()
                    }
                }
                Item { Layout.fillWidth: true }
                DialogButton {
                    text: qsTranslate("UI","Отмена")
                    onClicked: exportPopup.close()
                }
                Button {
                    id: applyExport
                    text: qsTranslate("UI","Применить")
                    enabled: !exportPopup.problem
                    font.pixelSize: 13; font.weight: Font.DemiBold
                    Layout.preferredHeight: 35; horizontalPadding: 18
                    palette.buttonText: "white"
                    onClicked: {
                        window.exportOptions=exportPopup.options(false)
                        exportPopup.close()
                    }
                    background: Rectangle {
                        radius: 9
                        color: !applyExport.enabled ? window.inset : applyExport.hovered ? window.primaryHover : window.primary
                    }
                }
            }
        }
    }

    component ChannelDateField: TextField {
        id: dateField
        Layout.preferredWidth: 140; Layout.preferredHeight: 44
        placeholderText: qsTranslate("UI","ДД.ММ.ГГГГ")
        placeholderTextColor: window.disabledInk
        color: enabled ? window.ink : window.disabledInk
        font.pixelSize: 15; leftPadding: 12; rightPadding: 12
        selectByMouse: true
        background: Rectangle {
            radius: 11; color: dateField.enabled ? window.field : window.faint
            border.color: dateField.activeFocus ? window.accent : window.stroke
        }
    }

    Popup {
        id: channelPopup
        parent: Overlay.overlay
        anchors.centerIn: parent
        readonly property var preview: backend.channelPreview
        readonly property bool reviewing: preview.count > 0
        property bool edited: false
        width: Math.min(reviewing ? 720 : 620, window.width - 40)
        height: reviewing ? Math.min(620,window.height - 44) : 426
        padding: 24
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        onClosed: backend.cancelChannel()
        background: Rectangle { radius: 16; color: window.popup; border.color: window.strongLine }
        function scan() {
            const kinds=[]
            if (channelVideos.checked) kinds.push("video")
            if (channelShorts.checked) kinds.push("short")
            if (channelStreams.checked) kinds.push("stream")
            edited=false
            backend.scanChannel(urlInput.text,channelQuality.currentValue,channelFromDate.text,
                                channelToDate.text,kinds,estimateChannelSize.checked)
        }
        function kindName(kind) {
            if (kind === "stream") return qsTranslate("UI","Запись трансляции")
            return kind === "short" ? "Shorts" : qsTranslate("UI","Видео")
        }

        ColumnLayout {
            anchors.fill: parent; spacing: 12
            RowLayout {
                Layout.fillWidth: true; spacing: 12
                Rectangle {
                    Layout.preferredWidth: 44; Layout.preferredHeight: 44
                    radius: 12; color: window.accentSoft
                    UiIcon { anchors.centerIn: parent; name: "list-video"; tint: window.accentInk; size: 23 }
                }
                ColumnLayout {
                    spacing: 3; Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                        text: channelPopup.reviewing ? channelPopup.preview.name : qsTranslate("UI","Канал или плейлист")
                        font.pixelSize: 20; font.bold: true; color: window.ink
                    }
                    Label {
                        Layout.fillWidth: true; elide: Text.ElideMiddle; textFormat: Text.PlainText
                        text: channelPopup.reviewing ? channelPopup.preview.folder : urlInput.text
                        color: window.muted; font.pixelSize: 12
                    }
                }
                Label {
                    visible: channelPopup.reviewing
                    text: channelQuality.displayText; font.pixelSize: 13; color: window.accentInk
                }
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: window.line }

            ColumnLayout {
                visible: !channelPopup.reviewing
                enabled: !backend.channelScanning
                Layout.fillWidth: true; spacing: 10
                GridLayout {
                    Layout.fillWidth: true
                    columns: 3; columnSpacing: 12; rowSpacing: 6
                    Label { text: qsTranslate("UI","Примерное качество"); color: window.muted; font.pixelSize: 13 }
                    Label { id: fromLabel; text: qsTranslate("UI","С даты"); color: window.muted; font.pixelSize: 13 }
                    Label { id: toLabel; text: qsTranslate("UI","По дату"); color: window.muted; font.pixelSize: 13 }
                    StyledCombo {
                        id: channelQuality
                        Layout.fillWidth: true
                        model: [
                            {label:"360p",value:360},{label:"480p",value:480},{label:"720p · HD",value:720},
                            {label:"1080p · Full HD",value:1080},{label:"1440p · QHD",value:1440},
                            {label:"2160p · 4K",value:2160},{label:qsTranslate("UI","Максимально доступное"),value:0}
                        ]
                        currentIndex: 3
                        onActivated: channelPopup.edited=true
                    }
                    ChannelDateField {
                        id: channelFromDate
                        Accessible.name: fromLabel.text
                        onTextEdited: channelPopup.edited=true
                    }
                    ChannelDateField {
                        id: channelToDate
                        Accessible.name: toLabel.text
                        onTextEdited: channelPopup.edited=true
                    }
                }
                Label {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: channelFromDate.text.trim().length || channelToDate.text.trim().length
                        ? qsTranslate("UI","Обе даты включены. Видео без даты публикации будут пропущены.")
                        : qsTranslate("UI","Оставьте даты пустыми для загрузки за всё время.")
                    color: window.muted; font.pixelSize: 12
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 24
                    StyledCheckBox {
                        id: channelVideos; text: qsTranslate("UI","Видео")
                        checked: true; onToggled: channelPopup.edited=true
                    }
                    StyledCheckBox {
                        id: channelShorts; text: "Shorts"
                        checked: true; onToggled: channelPopup.edited=true
                    }
                    StyledCheckBox {
                        id: channelStreams; text: qsTranslate("UI","Записи трансляций")
                        checked: true; onToggled: channelPopup.edited=true
                    }
                }
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: window.line }
                StyledCheckBox {
                    id: estimateChannelSize
                    text: qsTranslate("UI","Оценить размер загрузки")
                    onToggled: channelPopup.edited=true
                }
                Label {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: qsTranslate("UI","Для проверки дат и размера может потребоваться запрос к каждому видео.")
                    color: window.muted; font.pixelSize: 12
                }
            }

            RowLayout {
                visible: channelPopup.reviewing; Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true; color: window.ink; font.pixelSize: 14; font.bold: true
                    text: qsTranslate("UI","Выбрано %1 из %2").arg(channelPopup.preview.selectedCount).arg(channelPopup.preview.count)
                }
                DialogButton {
                    id: channelSelectAll
                    readonly property bool all: channelPopup.preview.selectedCount === channelPopup.preview.count
                    text: all ? qsTranslate("UI","Снять все") : qsTranslate("UI","Выбрать все")
                    onClicked: channelPopup.preview.setAll(!all)
                }
            }
            ListView {
                id: channelList
                visible: channelPopup.reviewing
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
                clip: true; spacing: 4
                model: channelPopup.opened && channelPopup.reviewing ? channelPopup.preview : null
                ScrollBar.vertical: ScrollBar { }
                delegate: ItemDelegate {
                    id: previewRow
                    required property int index
                    required property var video
                    required property bool chosen
                    width: channelList.width - 12; height: 66; padding: 8
                    Accessible.name: video.title
                    Accessible.checkable: true; Accessible.checked: chosen
                    onClicked: channelPopup.preview.setChosen(index,!chosen)
                    background: Rectangle {
                        radius: 10; color: previewRow.hovered ? window.hover : window.field
                        border.color: previewRow.visualFocus ? window.accent : window.line
                    }
                    contentItem: RowLayout {
                        spacing: 12
                        StyledCheckBox {
                            checked: previewRow.chosen
                            Accessible.name: previewRow.video.title
                            onToggled: channelPopup.preview.setChosen(previewRow.index,checked)
                        }
                        Rectangle {
                            Layout.preferredWidth: 86; Layout.preferredHeight: 48
                            radius: 5; color: window.inset
                            Image {
                                id: rowImage; anchors.fill: parent; asynchronous: true
                                source: previewRow.video.thumbnail || ""
                                sourceSize.width: 172; sourceSize.height: 96
                                fillMode: Image.PreserveAspectCrop; clip: true
                            }
                            UiIcon { anchors.centerIn: parent; name: "film"; tint: window.muted; visible: rowImage.status !== Image.Ready }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 4
                            Label {
                                Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                                text: previewRow.video.title; color: window.ink; font.pixelSize: 14; font.weight: Font.DemiBold
                                ToolTip.visible: previewRow.hovered && truncated
                                ToolTip.text: text
                            }
                            Label {
                                Layout.fillWidth: true; elide: Text.ElideRight
                                text: [channelPopup.kindName(previewRow.video.kind),
                                       previewRow.video.published ? Qt.formatDate(previewRow.video.published,"dd.MM.yyyy") : "",
                                       previewRow.video.duration].filter(Boolean).join("   ·   ")
                                color: window.muted; font.pixelSize: 12
                            }
                        }
                        Label {
                            visible: estimateChannelSize.checked
                            text: previewRow.video.bytes ? window.formatSize(previewRow.video.bytes) : "—"
                            color: window.muted; font.pixelSize: 12
                        }
                    }
                }
            }
            Item { visible: !channelPopup.reviewing; Layout.fillHeight: true }
            Label {
                id: channelStatusLabel
                visible: !channelPopup.edited && backend.channelStatus.length > 0
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: backend.channelStatus; textFormat: Text.PlainText
                color: window.accentInk; font.pixelSize: 12
                maximumLineCount: 2; elide: Text.ElideRight
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                Label {
                    visible: channelPopup.reviewing && estimateChannelSize.checked && channelPopup.preview.selectedCount > 0
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    color: window.secondary; font.pixelSize: 13
                    text: window.formatSize(channelPopup.preview.totalBytes) +
                          (channelPopup.preview.totalBytes && channelPopup.preview.unknownSizes
                           ? qsTranslate("UI"," · ещё %1 без оценки").arg(channelPopup.preview.unknownSizes) : "")
                }
                Item { Layout.fillWidth: true; visible: !channelPopup.reviewing || !estimateChannelSize.checked || !channelPopup.preview.selectedCount }
                DialogButton {
                    visible: channelPopup.reviewing
                    text: qsTranslate("UI","Назад")
                    onClicked: backend.cancelChannel()
                }
                DialogButton {
                    text: backend.channelScanning ? qsTranslate("UI","Отмена") : qsTranslate("UI","Закрыть")
                    onClicked: backend.channelScanning ? backend.cancelChannel() : channelPopup.close()
                }
                Button {
                    id: startChannelButton
                    palette.buttonText: "white"; font.pixelSize: 13; font.weight: Font.DemiBold
                    Layout.preferredHeight: 35; horizontalPadding: 16
                    text: backend.channelScanning ? qsTranslate("UI","Получаем список…")
                          : channelPopup.reviewing ? qsTranslate("UI","Скачать (%1)").arg(channelPopup.preview.selectedCount)
                          : qsTranslate("UI","Показать видео")
                    enabled: !backend.channelScanning && (channelPopup.reviewing ? channelPopup.preview.selectedCount > 0
                        : channelVideos.checked || channelShorts.checked || channelStreams.checked)
                    onClicked: channelPopup.reviewing ? backend.enqueueChannel() : channelPopup.scan()
                    background: Rectangle {
                        radius: 9
                        color: !startChannelButton.enabled ? window.inset : startChannelButton.hovered ? window.primaryHover : window.primary
                    }
                }
            }
        }
    }

    Rectangle {
        id: updateToast
        anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.margins: 18
        z: 100
        width: 336; height: 82; radius: 14
        visible: !setupPopup.visible && !settingsPopup.visible && !changelogPopup.visible && (window.showAppUpdate || (window.unseenUpdate && !installer.busy))
        color: updateLink.hovered ? window.accentHover : window.accentSoft
        border.color: window.accentLine
        Button {
            id: updateLink
            anchors.fill: parent; anchors.rightMargin: 42
            background: Item {}
            Accessible.name: window.showAppUpdate ? qsTranslate("UI","Открыть Kadruno ") + installer.appRelease + qsTranslate("UI"," на GitHub") : qsTranslate("UI","Обновить ") + window.updateNames
            contentItem: Column {
                leftPadding: 12; topPadding: 8; spacing: 5
                Label { text: window.showAppUpdate ? qsTranslate("UI","Обновление Kadruno ") + installer.appRelease : qsTranslate("UI","Доступно обновление"); color: window.ink; font.pixelSize: 15; font.bold: true }
                RowLayout {
                    spacing: 5
                    Label { text: window.showAppUpdate ? qsTranslate("UI","Открыть выпуск на GitHub") : window.updateNames + qsTranslate("UI","  ·  Открыть настройки"); color: window.accentInk; font.pixelSize: 13 }
                    UiIcon { name: window.showAppUpdate ? "external-link" : "arrow-right"; tint: window.accentInk; size: 14 }
                }
            }
            onClicked: {
                if (window.showAppUpdate) window.openAppRelease()
                else settingsPopup.open()
            }
        }
        ToolButton {
            id: dismissUpdateButton
            anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 5
            contentItem: UiIcon { name: "x"; size: 16; tint: window.accentInk }
            Accessible.name: qsTranslate("UI","Скрыть уведомление")
            onClicked: {
                if (window.showAppUpdate) window.dismissedApp=installer.appRelease
                else window.dismissUpdates()
            }
        }
    }

    function showReleaseNotes() {
        if (backend.changelogPending()) changelogPopup.open()
    }
    Component.onCompleted: {
        if (backend.firstToolCheck() && setupPopup.missing.length) Qt.callLater(setupPopup.open)
        else Qt.callLater(window.showReleaseNotes)
    }

    Popup {
        id: setupPopup
        readonly property string missing: [!backend.resolvedYtDlpPath ? "yt-dlp" : "",
                                          !backend.resolvedFFmpegPath ? "FFmpeg + ffprobe" : ""].filter(Boolean).join(qsTranslate("UI"," и "))
        anchors.centerIn: Overlay.overlay
        width: Math.min(470,window.width-48)
        height: setupBody.implicitHeight+48
        modal: true
        focus: true
        padding: 24
        closePolicy: installer.busy ? Popup.NoAutoClose : Popup.CloseOnEscape
        background: Rectangle { radius: 18; color: window.popup; border.color: window.strongLine }
        onClosed: Qt.callLater(window.showReleaseNotes)
        ColumnLayout {
            id: setupBody
            width: parent.width
            spacing: 15
            RowLayout {
                spacing: 10
                UiIcon { name: setupPopup.missing ? "download" : "check"; tint: window.accentInk }
                Label {
                    text: setupPopup.missing ? qsTranslate("UI","Нужны дополнительные программы") : qsTranslate("UI","Всё готово")
                    color: window.ink; font.pixelSize: 19; font.bold: true
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                }
            }
            Label {
                visible: !!setupPopup.missing
                text: qsTranslate("UI","Не удалось найти %1.").arg(setupPopup.missing)
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: window.warning; font.pixelSize: 15
            }
            Label {
                visible: !installer.busy && !!setupPopup.missing
                text: qsTranslate("UI","yt-dlp скачивает файлы, а FFmpeg обрабатывает видео и звук. Нажмите «Обновить», чтобы скачать недостающие программы с GitHub. Если они уже установлены, укажите пути в настройках.")
                color: window.secondary; Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 14
            }
            Label {
                visible: installer.status.length>0
                text: installer.status; textFormat: Text.PlainText
                Layout.fillWidth: true; wrapMode: Text.Wrap; color: window.secondary
            }
            ProgressBar { Layout.fillWidth: true; visible: installer.busy; from: 0; to: 100; value: installer.progress }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                DialogButton {
                    id: deferSetup
                    text: installer.busy ? qsTranslate("UI","Отмена") : setupPopup.missing ? qsTranslate("UI","Позже") : qsTranslate("UI","Закрыть")
                    onClicked: installer.busy ? installer.cancel() : setupPopup.close()
                }
                DialogButton {
                    id: installMissing
                    visible: !!setupPopup.missing && !installer.busy
                    text: qsTranslate("UI","Обновить")
                    palette.buttonText: "white"
                    background: Rectangle { radius: 9; color: installMissing.hovered ? window.primaryHover : window.primary }
                    onClicked: installer.installMissing(!backend.resolvedYtDlpPath,!backend.resolvedFFmpegPath)
                }
            }
        }
    }

    Popup {
        id: changelogPopup
        anchors.centerIn: Overlay.overlay
        width: Math.min(524,window.width-48)
        height: Math.min(window.height-40,notesColumn.implicitHeight+162)
        padding: 24
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { radius: 18; color: window.popup; border.color: window.strongLine }
        onOpened: {
            notesScroll.contentItem.contentY=0
            backend.markChangelogShown()
            dismissChangelog.forceActiveFocus()
        }
        ColumnLayout {
            anchors.fill: parent
            spacing: 16
            RowLayout {
                Layout.fillWidth: true
                Label {
                    id: changelogTitle
                    text: qsTranslate("UI","Что нового")
                    color: window.ink
                    font.pixelSize: 23; font.bold: true
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    implicitWidth: buildLabel.implicitWidth+22
                    implicitHeight: 28
                    radius: 14
                    color: window.accentSoft
                    Label {
                        id: buildLabel
                        anchors.centerIn: parent
                        text: "Kadruno " + Qt.application.version
                        font.pixelSize: 13; font.weight: Font.DemiBold
                        color: window.accentInk
                    }
                }
            }
            ScrollView {
                id: notesScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 0
                clip: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                ColumnLayout {
                    id: notesColumn
                    width: notesScroll.availableWidth-10
                    spacing: 16
                    Repeater {
                        model: backend.changelog
                        delegate: RowLayout {
                            required property var modelData
                            readonly property var entry: modelData[backend.uiLanguage]
                            id: changeRow
                            Layout.fillWidth: true
                            spacing: 14
                            Rectangle {
                                Layout.alignment: Qt.AlignTop
                                Layout.preferredWidth: 36; Layout.preferredHeight: 36
                                color: window.accentSoft; radius: 11
                                UiIcon {
                                    anchors.centerIn: parent
                                    name: changeRow.modelData.icon
                                    tint: window.accent
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                Label {
                                    Layout.fillWidth: true
                                    text: changeRow.entry.title
                                    color: window.ink; font.pixelSize: 15; font.weight: Font.DemiBold
                                    wrapMode: Text.WordWrap
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: changeRow.entry.text
                                    color: window.muted; font.pixelSize: 14
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }
                }
            }
            Button {
                id: dismissChangelog
                Layout.alignment: Qt.AlignRight
                Layout.preferredWidth: 118; Layout.preferredHeight: 38
                text: qsTranslate("UI","Понятно")
                font.pixelSize: 14; font.weight: Font.DemiBold
                palette.buttonText: "white"
                background: Rectangle {
                    radius: 10
                    color: dismissChangelog.hovered ? window.primaryHover : window.primary
                }
                onClicked: changelogPopup.close()
            }
        }
    }

    Popup {
        id: settingsPopup
        onAboutToShow: backend.refreshBrowsers()
        onOpened: window.dismissUpdates()
        onClosed: window.dismissUpdates()
        x: (window.width - width) / 2
        y: (window.height - height) / 2
        width: Math.min(480, window.width - 48)
        height: Math.min(window.height-30, Math.max(368,settingsBody.implicitHeight+64))
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { radius: 16; color: window.popup; border.color: window.strongLine }
        ColumnLayout {
            id: settingsBody
            anchors.fill: parent; anchors.margins: 18; spacing: 9
            Label { text: qsTranslate("UI","Настройки и обновления"); font.pixelSize: 19; font.bold: true; color: window.ink }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 200
                    RowLayout {
                        spacing: 6
                        UiIcon { name: "languages"; size: 16; tint: window.secondary }
                        Label { text: qsTranslate("UI","Язык интерфейса"); color: window.ink }
                    }
                    StyledCombo {
                        id: languageChoice
                        Layout.fillWidth: true
                        model: [{label:qsTranslate("UI","Как в системе"),value:"auto"},
                                {label:"Русский",value:"ru"},{label:"English",value:"en"}]
                        Component.onCompleted: currentIndex=indexOfValue(backend.language)
                        onActivated: index => {
                            window.changeLanguage(model[index].value)
                            currentIndex=indexOfValue(backend.language)
                        }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 200
                    RowLayout {
                        spacing: 6
                        UiIcon { name: "globe"; size: 16; tint: window.secondary }
                        Label { text: qsTranslate("UI","Браузер"); color: window.ink }
                    }
                    StyledCombo {
                        id: browserChoice
                        Layout.fillWidth: true
                        model: {
                            const available=backend.browsers
                            const options=[{label:"Google Chrome",value:"chrome"},
                                           {label:"Mozilla Firefox",value:"firefox"},
                                           {label:"Microsoft Edge",value:"edge"},
                                           {label:"Opera",value:"opera"},
                                           {label:"Brave",value:"brave"},
                                           {label:qsTranslate("UI","Яндекс Браузер"),value:"yandex"},
                                           {label:"Vivaldi",value:"vivaldi"}]
                            return [{label:qsTranslate("UI","По умолчанию"),value:"system"}]
                                    .concat(options.filter(item => available.includes(item.value)))
                        }
                        function syncSelection() { currentIndex=Math.max(0,indexOfValue(backend.browser)) }
                        Component.onCompleted: syncSelection()
                        onModelChanged: Qt.callLater(syncSelection)
                        onActivated: index => backend.browser=model[index].value
                        Connections {
                            target: backend
                            function onBrowserChanged() { browserChoice.syncSelection() }
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    color: window.ink
                    text: "Kadruno " + Qt.application.version
                    font.pixelSize: 14; font.weight: Font.DemiBold
                }
                DialogButton {
                    id: changelogButton
                    visible: backend.changelog.length>0
                    text: qsTranslate("UI","Что нового")
                    onClicked: changelogPopup.open()
                }
                Label {
                    visible: !window.appAvailable
                    color: installer.appState === "current" ? window.success : window.muted
                    text: installer.appState === "current" ? qsTranslate("UI","Последняя версия")
                          : installer.appState === "checking" ? qsTranslate("UI","Проверка…")
                          : qsTranslate("UI","Версию не удалось проверить")
                }
                DialogButton {
                    id: appReleaseButton
                    visible: window.appAvailable
                    text: installer.appRelease + qsTranslate("UI"," на GitHub")
                    contentItem: RowLayout {
                        spacing: 6
                        Label { text: appReleaseButton.text; font: appReleaseButton.font; color: window.secondary }
                        UiIcon { name: "external-link"; size: 15; tint: window.secondary }
                    }
                    onClicked: window.openAppRelease()
                }
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: window.line }
            Label {
                id: ytVersionLabel
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: backend.resolvedYtDlpPath
                    ? backend.resolvedYtDlpPath.split("/").pop() + (installer.ytVersion ? "  ·  " + installer.ytVersion : "")
                    : qsTranslate("UI","yt-dlp · не найден")
                color: backend.ytDlpPath && !backend.resolvedYtDlpPath ? window.warning : window.muted
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                TextField {
                    id: ytPathField
                    enabled: !installer.busy
                    Layout.fillWidth: true; Layout.minimumWidth: 80
                    text: backend.ytDlpPath || backend.resolvedYtDlpPath
                    ToolTip.visible: hovered && text.length>0
                    ToolTip.text: text
                    Layout.preferredHeight: 40
                    placeholderText: qsTranslate("UI","Автоматический поиск")
                    placeholderTextColor: window.disabledInk
                    color: window.ink; font.pixelSize: 13
                    background: Rectangle { radius: 9; color: window.field; border.color: window.stroke }
                    onEditingFinished: {
                        if (text !== (backend.ytDlpPath || backend.resolvedYtDlpPath)) backend.ytDlpPath=text
                        text=Qt.binding(() => backend.ytDlpPath || backend.resolvedYtDlpPath)
                    }
                }
                DialogButton {
                    id: browseYt
                    Layout.preferredHeight: 40
                    Layout.preferredWidth: 42
                    enabled: !installer.busy
                    Accessible.name: qsTranslate("UI","Выбрать yt-dlp")
                    ToolTip.visible: hovered
                    ToolTip.text: Accessible.name
                    contentItem: Item {
                        UiIcon { name: "folder-open"; anchors.centerIn: parent; tint: window.secondary }
                    }
                    onClicked: backend.chooseYtDlp()
                }
                Button {
                    id: installYtButton
                    Layout.preferredHeight: 40; Layout.preferredWidth: 105
                    text: window.toolButtonText(installer.ytState,backend.resolvedYtDlpPath)
                    enabled: !installer.busy && installer.ytState !== "current" && installer.ytState !== "checking"
                    palette.disabled.buttonText: installer.ytState === "current" ? window.success : window.disabledInk
                    font.pixelSize: 13; palette.buttonText: "#ffffff"
                    background: Rectangle { radius: 9; color: installYtButton.enabled ? window.primary : window.inset }
                    onClicked: installer.installYtDlp()
                }
            }
            DialogButton {
                id: selectDownloadedYt
                readonly property string file: settingsPopup.visible ? backend.downloadedX86Path() : ""
                visible: file.length>0 && backend.resolvedYtDlpPath.toLowerCase() !== file.toLowerCase()
                enabled: !installer.busy && !backend.analyzing && !backend.channelScanning
                text: qsTranslate("UI","Выбрать yt-dlp_x86.exe из папки «Загрузки»")
                font.pixelSize: 12
                ToolTip.visible: hovered
                ToolTip.text: file
                onClicked: backend.ytDlpPath=file
            }
            Label { text: backend.resolvedFFmpegPath ? qsTranslate("UI","FFmpeg + ffprobe · уже доступны") : qsTranslate("UI","FFmpeg + ffprobe · не найдены"); color: window.muted }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                TextField {
                    Layout.fillWidth: true; text: backend.ffmpegPath || backend.resolvedFFmpegPath
                    Layout.preferredHeight: 40
                    placeholderText: qsTranslate("UI","Автоматический поиск")
                    placeholderTextColor: window.disabledInk
                    color: window.ink; font.pixelSize: 13
                    background: Rectangle { radius: 9; color: window.field; border.color: window.stroke }
                    onEditingFinished: backend.ffmpegPath=text
                }
                Button {
                    id: installFfButton
                    Layout.preferredHeight: 40; Layout.preferredWidth: 105
                    text: window.toolButtonText(installer.ffState,backend.resolvedFFmpegPath)
                    enabled: !installer.busy && installer.ffState !== "current" && installer.ffState !== "checking"
                    palette.disabled.buttonText: installer.ffState === "current" ? window.success : window.disabledInk
                    font.pixelSize: 13; palette.buttonText: "#ffffff"
                    background: Rectangle { radius: 9; color: installFfButton.enabled ? window.primary : window.inset }
                    onClicked: installer.installFFmpeg()
                }
            }
            DialogButton {
                text: qsTranslate("UI","Найти установленный FFmpeg · без скачивания")
                enabled: !installer.busy
                font.pixelSize: 12
                onClicked: backend.useExistingFFmpeg()
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: installer.ytState === "unknown" || installer.ffState === "unknown"
                color: window.warning; font.pixelSize: 12
                text: qsTranslate("UI","Не удалось проверить ") + [installer.ytState === "unknown" ? "yt-dlp" : "",
                      installer.ffState === "unknown" ? "FFmpeg" : ""].filter(name => name.length).join(qsTranslate("UI"," и ")) + qsTranslate("UI",". Можно обновить вручную.")
            }
            Label {
                visible: installer.status.length > 0
                text: installer.status; color: window.accentInk
                wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
            ProgressBar {
                visible: installer.busy
                Layout.fillWidth: true
                from: 0; to: 100; value: installer.progress
            }
            Item { Layout.fillHeight: true }
            RowLayout {
                Layout.fillWidth: true
                DialogButton {
                    id: checkUpdatesButton
                    text: qsTranslate("UI","Проверить обновления")
                    contentItem: RowLayout {
                        spacing: 7
                        opacity: checkUpdatesButton.enabled ? 1 : 0.6
                        UiIcon { name: "refresh-cw"; size: 16; tint: window.secondary }
                        Label { text: checkUpdatesButton.text; font: checkUpdatesButton.font; color: window.secondary }
                    }
                    enabled: !installer.busy && installer.appState !== "checking" && installer.ytState !== "checking" && installer.ffState !== "checking"
                    onClicked: installer.checkUpdates()
                }
                Item { Layout.fillWidth: true }
                DialogButton { visible: installer.busy; text: qsTranslate("UI","Отмена"); onClicked: installer.cancel() }
                Button {
                    text: qsTranslate("UI","Закрыть")
                    Layout.preferredHeight: 35; horizontalPadding: 18
                    palette.buttonText: "white"
                    background: Rectangle { radius: 9; color: parent.hovered ? window.primaryHover : window.primary }
                    onClicked: settingsPopup.close()
                }
            }
        }
    }
}
