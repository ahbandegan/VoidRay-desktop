import QtQuick
import VoidRay

Rectangle {
    id: root
    property string countryCode: ""
    property int avatarSize: 40

    width: avatarSize
    height: avatarSize
    radius: avatarSize / 2
    color: StarRayTheme.surfaceContainerHigh
    border.width: 1
    border.color: StarRayTheme.outlineVariant
    clip: true

    Canvas {
        id: flagCanvas
        anchors.fill: parent
        visible: root.countryCode.length > 0
        onPaint: {
            var ctx = getContext("2d")
            var w = width
            var h = height
            ctx.reset()

            // Clip to circle
            ctx.beginPath()
            ctx.arc(w / 2, h / 2, Math.min(w, h) / 2, 0, Math.PI * 2)
            ctx.closePath()
            ctx.clip()

            var cBlack = "#111827"
            var cRed = "#DC2626"
            var cGold = "#F59E0B"
            var cWhite = "#F8FAFC"
            var cBlue = "#2563EB"
            var cNavy = "#1E3A8A"
            var cGreen = "#10B981"

            var thirdH = h / 3.0
            var thirdW = w / 3.0
            var cc = root.countryCode

            function rect(col, x, y, rw, rh) { ctx.fillStyle = col; ctx.fillRect(x, y, rw, rh) }
            function circle(col, cx, cy, r) { ctx.fillStyle = col; ctx.beginPath(); ctx.arc(cx, cy, r, 0, Math.PI * 2); ctx.fill() }
            function line(col, x1, y1, x2, y2, lw) { ctx.strokeStyle = col; ctx.lineWidth = lw; ctx.beginPath(); ctx.moveTo(x1, y1); ctx.lineTo(x2, y2); ctx.stroke() }

            if (cc === "DE") {
                rect(cBlack, 0, 0, w, thirdH)
                rect(cRed, 0, thirdH, w, thirdH)
                rect(cGold, 0, thirdH * 2, w, h - thirdH * 2)
            } else if (cc === "NL") {
                rect(cRed, 0, 0, w, thirdH)
                rect(cWhite, 0, thirdH, w, thirdH)
                rect(cBlue, 0, thirdH * 2, w, h - thirdH * 2)
            } else if (cc === "GB") {
                rect(cNavy, 0, 0, w, h)
                line(cWhite, 0, 0, w, h, w * 0.16)
                line(cWhite, w, 0, 0, h, w * 0.16)
                line(cWhite, w / 2, 0, w / 2, h, w * 0.26)
                line(cWhite, 0, h / 2, w, h / 2, h * 0.26)
                line(cRed, w / 2, 0, w / 2, h, w * 0.14)
                line(cRed, 0, h / 2, w, h / 2, h * 0.14)
            } else if (cc === "US") {
                rect(cWhite, 0, 0, w, h)
                var sh = h / 7.0
                for (var i = 0; i < 7; i += 2) rect(cRed, 0, i * sh, w, sh)
                rect(cNavy, 0, 0, w * 0.52, h * 0.54)
            } else if (cc === "SG") {
                rect(cRed, 0, 0, w, h / 2)
                rect(cWhite, 0, h / 2, w, h / 2)
                circle(cWhite, w * 0.32, h * 0.26, w * 0.13)
            } else if (cc === "JP") {
                rect(cWhite, 0, 0, w, h)
                circle(cRed, w / 2, h / 2, w * 0.23)
            } else if (cc === "FR") {
                rect(cNavy, 0, 0, thirdW, h)
                rect(cWhite, thirdW, 0, thirdW, h)
                rect(cRed, thirdW * 2, 0, w - thirdW * 2, h)
            } else if (cc === "CA") {
                rect(cRed, 0, 0, w * 0.26, h)
                rect(cWhite, w * 0.26, 0, w * 0.48, h)
                rect(cRed, w * 0.74, 0, w * 0.26, h)
                circle(cRed, w / 2, h / 2, w * 0.14)
            } else if (cc === "TR") {
                rect(cRed, 0, 0, w, h)
                circle(cWhite, w * 0.44, h / 2, w * 0.21)
                circle(cRed, w * 0.49, h / 2, w * 0.17)
                circle(cWhite, w * 0.67, h / 2, w * 0.07)
            } else if (cc === "FI") {
                rect(cWhite, 0, 0, w, h)
                rect(cNavy, w * 0.30, 0, w * 0.20, h)
                rect(cNavy, 0, h * 0.40, w, h * 0.20)
            } else if (cc === "SE") {
                rect(cBlue, 0, 0, w, h)
                rect(cGold, w * 0.30, 0, w * 0.18, h)
                rect(cGold, 0, h * 0.41, w, h * 0.18)
            } else if (cc === "CH") {
                rect(cRed, 0, 0, w, h)
                rect(cWhite, w * 0.41, h * 0.22, w * 0.18, h * 0.56)
                rect(cWhite, w * 0.22, h * 0.41, w * 0.56, h * 0.18)
            } else if (cc === "AE") {
                rect(cGreen, w * 0.28, 0, w * 0.72, thirdH)
                rect(cWhite, w * 0.28, thirdH, w * 0.72, thirdH)
                rect(cBlack, w * 0.28, thirdH * 2, w * 0.72, h - thirdH * 2)
                rect(cRed, 0, 0, w * 0.28, h)
            } else if (cc === "AU") {
                rect(cNavy, 0, 0, w, h)
                rect(cRed, 0, 0, w * 0.45, h * 0.45)
                circle(cWhite, w * 0.72, h * 0.36, w * 0.08)
                circle(cWhite, w * 0.66, h * 0.66, w * 0.06)
            } else if (cc === "HK") {
                rect(cRed, 0, 0, w, h)
                circle(cWhite, w / 2, h / 2, w * 0.20)
            } else if (cc === "KR") {
                rect(cWhite, 0, 0, w, h)
                circle(cRed, w / 2, h * 0.45, w * 0.22)
                circle(cBlue, w / 2, h * 0.57, w * 0.18)
            } else if (cc === "IR") {
                rect(cGreen, 0, 0, w, thirdH)
                rect(cWhite, 0, thirdH, w, thirdH)
                rect(cRed, 0, thirdH * 2, w, h - thirdH * 2)
                circle(cRed, w / 2, h / 2, w * 0.09)
            }

            // Crisp hairline border ring
            ctx.strokeStyle = "#1E293B"
            ctx.lineWidth = 2
            ctx.beginPath()
            ctx.arc(w / 2, h / 2, Math.min(w, h) / 2 - 1, 0, Math.PI * 2)
            ctx.stroke()
        }
    }

    onCountryCodeChanged: flagCanvas.requestPaint()

    MaterialIcon {
        anchors.centerIn: parent
        visible: root.countryCode.length === 0
        name: "public"
        iconSize: Math.round(root.avatarSize * 0.52)
        color: StarRayTheme.primary
    }
}
