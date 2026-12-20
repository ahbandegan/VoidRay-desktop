pragma Singleton
import QtQuick

QtObject {
    // Canonical StarRay Dark System Color Palette (exact match to Android Color.kt)
    readonly property color background: "#090D16"
    readonly property color textOnBackground: "#F8FAFC"

    readonly property color surface: "#111827"
    readonly property color textOnSurface: "#F8FAFC"
    readonly property color surfaceContainer: "#161F30"
    readonly property color textOnSurfaceContainer: "#F8FAFC"
    readonly property color surfaceContainerHigh: "#1E293B"
    readonly property color textOnSurfaceContainerHigh: "#F8FAFC"
    readonly property color textOnSurfaceVariant: "#94A3B8"

    readonly property color outline: "#334155"
    readonly property color outlineVariant: "#1E293B"

    readonly property color primary: "#06D6F0"
    readonly property color textOnPrimary: "#001F24"
    readonly property color primaryContainer: "#00363E"
    readonly property color textOnPrimaryContainer: "#9FEFFF"

    readonly property color secondary: "#2563EB"
    readonly property color textOnSecondary: "#FFFFFF"
    readonly property color secondaryContainer: "#002A78"
    readonly property color textOnSecondaryContainer: "#DBE1FF"

    readonly property color success: "#10B981"
    readonly property color textOnSuccess: "#002113"
    readonly property color successContainer: "#003824"
    readonly property color textOnSuccessContainer: "#6FFBBE"

    readonly property color warning: "#F59E0B"
    readonly property color textOnWarning: "#2A1700"
    readonly property color warningContainer: "#2E2514"

    readonly property color error: "#DC2626"
    readonly property color textOnError: "#FFFFFF"
    readonly property color errorContainer: "#410004"
    readonly property color textOnErrorContainer: "#FFDAD7"

    // Spacing grid (4px/8px matching Android Spacing.kt)
    readonly property int gutterXs: 4
    readonly property int gutterSm: 8
    readonly property int gutterMd: 12
    readonly property int gutterLg: 16
    readonly property int gutterXl: 24
    readonly property int pageMargin: 16

    // Corner radii (matching Android Shape.kt)
    readonly property int radiusSm: 8
    readonly property int radiusDefault: 12
    readonly property int radiusMd: 16
    readonly property int radiusLg: 20
    readonly property int radiusXl: 24

    // Motion
    readonly property int animDuration: 150

    // Bundled Font Families (exact match to Android Type.kt)
    readonly property string fontDisplay: "Afacad Flux"
    readonly property string fontSans: "Instrument Sans"
    readonly property string fontMono: "Spline Sans Mono"

    function latencyColor(hasLatency, latencyMs) {
        if (!hasLatency) return textOnSurfaceVariant
        if (latencyMs < 0) return error
        if (latencyMs < 300) return success
        if (latencyMs <= 700) return warning
        return error
    }
}
