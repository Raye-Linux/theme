// Whether the Christmas hat and the flakes show now. The date is read
// again at midnight and every hour until the last day, then never: nothing stays running.
// Not shown to someone who asked for more contrast.
import QtQuick

import "christmasdates.js" as Dates

QtObject {
    id: season
    objectName: "christmasSeason"

    property var now: new Date()
    readonly property bool moreContrast: {
        const a = Application.styleHints.accessibility
        return a !== undefined && a.contrastPreference === Qt.HighContrast
    }
    readonly property bool days: Dates.isOn(now)
    readonly property bool on: days && !moreContrast

    // a short greeting for where there is room
    readonly property string words: {
        switch (Dates.wordsOf(now)) {
        case "christmas": return i18nd("raye_shell_start", "Merry Christmas")
        case "holidays": return i18nd("raye_shell_start", "Happy holidays")
        case "newYear": return i18nd("raye_shell_start", "Happy New Year")
        }
        return ""
    }

    readonly property Timer hourly: Timer {
        // at midnight, and each hour for a clock that is set or a PC that slept
        interval: Math.max(1000, Math.min(3600000, new Date(season.now.getFullYear(), season.now.getMonth(),
                                                            season.now.getDate() + 1, 0, 0, 1) - season.now))
        repeat: true
        running: Dates.dayOf(season.now) <= Dates.last
        onTriggered: season.now = new Date()
    }
}
