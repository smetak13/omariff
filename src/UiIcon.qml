import QtQuick

Item {
    id: icon

    property string name: ""
    property color color: theme.foreground
    property real size: 16
    property real strokeWidth: 1.8

    implicitWidth: size
    implicitHeight: size

    function hexRgb(c) {
        const toHex = v => {
            const h = Math.max(0, Math.min(255, Math.round(v * 255))).toString(16)
            return h.length < 2 ? "0" + h : h
        }
        return "%23" + toHex(c.r) + toHex(c.g) + toHex(c.b)
    }

    function svgBody(iconName) {
        switch (iconName) {
        case "home":
            return "<path d='M3 10.5 12 3l9 7.5'/><path d='M5 10v10h14V10'/>"
        case "clock":
            return "<circle cx='12' cy='12' r='9'/><path d='M12 7v5l3 2'/>"
        case "star":
            return "<path d='m12 3 2.7 5.5 6.1.9-4.4 4.3 1 6.1-5.4-2.8-5.4 2.8 1-6.1-4.4-4.3 6.1-.9z'/>"
        case "star-fill":
            return "<path fill='COLOR' stroke='COLOR' stroke-width='1' d='m12 3 2.7 5.5 6.1.9-4.4 4.3 1 6.1-5.4-2.8-5.4 2.8 1-6.1-4.4-4.3 6.1-.9z'/>"
        case "folder":
            return "<path d='M3 7a2 2 0 0 1 2-2h5l2 2h7a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z'/>"
        case "search":
            return "<circle cx='11' cy='11' r='7'/><path d='m20 20-3.5-3.5'/>"
        case "plus":
            return "<path d='M12 5v14M5 12h14'/>"
        case "minus":
            return "<path d='M5 12h14'/>"
        case "upload":
            return "<path d='M12 16V4m0 0-4 4m4-4 4 4'/><path d='M4 17v2a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-2'/>"
        case "play":
            return "<path fill='COLOR' stroke='none' d='M7 5v14l11-7z'/>"
        case "pause":
            return "<rect fill='COLOR' stroke='none' x='6' y='5' width='4' height='14' rx='1'/><rect fill='COLOR' stroke='none' x='14' y='5' width='4' height='14' rx='1'/>"
        case "stop":
            return "<rect fill='COLOR' stroke='none' x='6' y='6' width='12' height='12' rx='2'/>"
        case "sliders":
            return "<path d='M4 21v-7M4 10V3M12 21v-9M12 8V3M20 21v-5M20 12V3M2 14h4M10 8h4M18 16h4'/>"
        case "tuner":
            return "<path d='M12 14 17 7'/><path d='M4.5 16.5a8.5 8.5 0 1 1 15 0'/><circle cx='12' cy='14' r='1.5'/>"
        case "edit":
            return "<path d='M12 20h9'/><path d='M16.5 3.5a2.1 2.1 0 1 1 3 3L7 19l-4 1 1-4Z'/>"
        case "loop":
            return "<path d='m17 2 4 4-4 4'/><path d='M3 11v-1a4 4 0 0 1 4-4h14'/><path d='m7 22-4-4 4-4'/><path d='M21 13v1a4 4 0 0 1-4 4H3'/>"
        case "metro":
            return "<path d='M6 20 10 4h4l4 16Z'/><path d='M12 15l5-7'/>"
        case "back":
            return "<path d='m15 18-6-6 6-6'/>"
        case "chevron-right":
            return "<path d='m9 18 6-6-6-6'/>"
        case "chevron-down":
            return "<path d='m6 9 6 6 6-6'/>"
        case "keyboard":
            return "<rect x='2' y='5' width='20' height='14' rx='2'/><path d='M6 9h.01M10 9h.01M14 9h.01M18 9h.01M8 13h8'/>"
        case "save":
            return "<path d='M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2Z'/><path d='M17 21v-8H7v8M7 3v5h8'/>"
        case "undo":
            return "<path d='M3 7v6h6'/><path d='M21 17a9 9 0 0 0-9-9 9 9 0 0 0-6.4 2.6L3 13'/>"
        case "redo":
            return "<path d='M21 7v6h-6'/><path d='M3 17a9 9 0 0 1 9-9 9 9 0 0 1 6.4 2.6L21 13'/>"
        case "close":
            return "<path d='M18 6 6 18M6 6l12 12'/>"
        case "trash":
            return "<path d='M3 6h18'/><path d='M8 6V4h8v2'/><path d='M19 6l-1 14H6L5 6'/><path d='M10 11v6M14 11v6'/>"
        case "settings":
            return "<circle cx='12' cy='12' r='3'/><path d='M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9c.26.604.852.997 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z'/>"
        case "refresh":
            return "<path d='M3 12a9 9 0 0 1 15-6.7L21 8'/><path d='M21 3v5h-5'/><path d='M21 12a9 9 0 0 1-15 6.7L3 16'/><path d='M3 21v-5h5'/>"
        case "bars":
            return "<path d='M4 6h16M4 12h16M4 18h10'/>"
        case "music":
            return "<path d='M9 18V5l12-2v13'/><circle cx='6' cy='18' r='3'/><circle cx='18' cy='16' r='3'/>"
        case "speed":
            return "<path d='M12 14l4-4'/><path d='M3.34 19a10 10 0 1 1 17.32 0'/>"
        default:
            return ""
        }
    }

    Image {
        anchors.centerIn: parent
        width: icon.size
        height: icon.size
        opacity: icon.color.a
        smooth: true
        mipmap: true
        sourceSize.width: Math.max(16, Math.ceil(icon.size * 2))
        sourceSize.height: Math.max(16, Math.ceil(icon.size * 2))
        source: {
            const hex = icon.hexRgb(icon.color)
            const body = icon.svgBody(icon.name).replace(/COLOR/g, hex)
            if (body.length === 0)
                return ""
            return "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='"
                + hex + "' stroke-width='" + icon.strokeWidth
                + "' stroke-linecap='round' stroke-linejoin='round'>" + body + "</svg>"
        }
    }
}
