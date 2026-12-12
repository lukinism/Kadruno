import QtQuick
import QtQuick.Shapes

Item {
    id: icon
    property string name: ""
    property color tint: "#b8bece"
    implicitWidth: 18
    implicitHeight: 18

    function outline() {
        switch (name) {
        case "sun": return "M16 12a4 4 0 1 1-8 0 4 4 0 1 1 8 0 M12 2v2 M12 20v2 M2 12h2 M20 12h2 M5 5l1.5 1.5 M17.5 17.5L19 19 M5 19l1.5-1.5 M17.5 6.5L19 5"
        case "moon": return "M20.5 14.3A9 9 0 0 1 9.7 3.5a9 9 0 1 0 10.8 10.8Z"
        case "link": return "M10 13a5 5 0 0 0 7.54.54l3-3a5 5 0 0 0-7.07-7.07l-1.72 1.71 M14 11a5 5 0 0 0-7.54-.54l-3 3a5 5 0 0 0 7.07 7.07l1.71-1.71"
        case "monitor": return "M3 4h18v13H3z M8 21h8 M12 17v4"
        case "film": return "M4 3h16v18H4z M8 3v18 M16 3v18 M4 8h4 M16 8h4 M4 16h4 M16 16h4"
        case "videoFile": return "M6 2h8l4 4v16H6z M14 2v5h4 M10 11l5 3-5 3z"
        case "music": return "M9 18V5l12-2v13 M9 8l12-2 M9 18c0 1.7-1.3 3-3 3s-3-1.3-3-3 1.3-3 3-3 3 1.3 3 3z M21 16c0 1.7-1.3 3-3 3s-3-1.3-3-3 1.3-3 3-3 3 1.3 3 3z"
        case "download": return "M12 3v12 M7 10l5 5 5-5 M4 18v3h16v-3"
        case "copy": return "M8 3h12v14H8z M4 7H3v14h13v-1"
        case "list": return "M8 6h13 M8 12h13 M8 18h13 M3 6h2 M3 12h2 M3 18h2"
        case "layers": return "M12 3 2 8l10 5 10-5-10-5z M2 12l10 5 10-5 M2 16l10 5 10-5"
        case "pause": return "M6 4h4v16H6z M14 4h4v16h-4z"
        case "play": return "M7 4l13 8-13 8z"
        case "trash": return "M4 7h16 M9 7V4h6v3 M6 7l1 13h10l1-13 M10 11v6 M14 11v6"
        default: return ""
        }
    }

    Shape {
        width: 24; height: 24
        anchors.centerIn: parent
        scale: Math.min(icon.width, icon.height, 20) / 24
        ShapePath {
            strokeColor: icon.tint
            strokeWidth: 1.8
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            fillColor: "transparent"
            PathSvg { path: icon.outline() }
        }
    }
}
