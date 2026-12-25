// Whether the Christmas hat and the flakes show now. The date is read
// again every hour until the last day, then never: nothing stays running.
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
        interval: 3600000
        repeat: true
        running: Dates.dayOf(season.now) <= Dates.last
        onTriggered: season.now = new Date()
    }
}
