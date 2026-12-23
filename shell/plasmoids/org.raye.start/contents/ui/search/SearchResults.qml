// What Search finds, without a face: it asks the runners, puts their
// matches together in Start's order and knows the chosen one. Search
// (SearchView.qml) and Start in the Windows 7 look draw it.
import QtQuick
import org.raye.shell

import "../menulogic.js" as Menu

Item {
    id: results
    objectName: "searchFound"

    property string query: ""
    property var backend: null

    readonly property var runner: backend ? backend.runner : null
    // [{ group, items: [{ name, icon, sub, url, favoriteId, g, row }] }]
    property var groups: []
    // the same, one row per line: { header } or { item }
    readonly property var rows: {
        const out = []
        for (let i = 0; i < groups.length; ++i) {
            out.push({ header: groups[i].group })
            for (let j = 0; j < groups[i].items.length; ++j)
                out.push({ item: groups[i].items[j] })
        }
        return out
    }
    property int currentIndex: -1
    readonly property var current: currentIndex >= 0 && currentIndex < rows.length ? rows[currentIndex].item : null

    // "No results" waits a moment: runners answer one after the other
    property bool settled: false
    Timer {
        id: settle
        interval: 600
        onTriggered: results.settled = true
    }

    onQueryChanged: {
        settled = false
        settle.restart()
        if (runner)
            runner.query = query
        currentIndex = -1
    }
    onRunnerChanged: if (runner) runner.query = query
    // nothing found, and nothing more to come
    readonly property bool nothing: rows.length === 0 && settled && runner !== null && !runner.querying

    function title(group) {
        switch (group) {
        case "best": return i18nd("raye_shell_start", "Best match")
        case "apps": return i18nd("raye_shell_start", "Apps")
        case "settings": return i18nd("raye_shell_start", "Settings")
        case "files": return i18nd("raye_shell_start", "Documents")
        case "store": return i18nd("raye_shell_start", "Get it from Raye Store")
        case "answers": return i18nd("raye_shell_start", "Calculations")
        default: return i18nd("raye_shell_start", "More results")
        }
    }

    function kindOf(item) {
        if (!item) return ""
        const g = Menu.searchGroup(backend ? backend.runnerIds[item.g] : "")
        if (g === "apps") return "app"
        if (g === "files") return "file"
        return g
    }
    function kindName(kind) {
        switch (kind) {
        case "app": return i18nd("raye_shell_start", "App")
        case "settings": return i18nd("raye_shell_start", "Raye Settings")
        case "file": return i18nd("raye_shell_start", "File")
        case "store": return i18nd("raye_shell_start", "Raye Store")
        case "answers": return i18nd("raye_shell_start", "Result")
        }
        return ""
    }
    // what a screen reader says of the chosen one: "Files, App"
    readonly property string currentWords: current ? [current.name, kindName(kindOf(current))].filter(w => w !== "").join(", ") : ""

    function firstItem(from, step) {
        for (let i = from; i >= 0 && i < rows.length; i += step)
            if (rows[i].item) return i
        return -1
    }
    // the next result up or down
    function step(by) {
        const n = firstItem(currentIndex + by, by)
        if (n >= 0)
            currentIndex = n
    }
    function open(item) {
        if (!item || !runner)
            return
        if (query.trim() !== "" && ShellSettings.recentSearches)
            ShellSettings.addRecentSearch(query.trim())
        backend.trigger(runner.modelForRow(item.g), item.row)
    }

    // The matches, read out of the runner's groups (one per runner, in the
    // order of backend.runnerIds) and put together again in Start's order.
    Instantiator {
        id: groupRows
        model: results.runner
        delegate: Instantiator {
            id: inner
            required property int index
            readonly property int g: index
            model: results.runner ? results.runner.modelForRow(index) : null
            delegate: QtObject {
                required property int index
                required property var model
                readonly property var entry: ({
                    name: model.display || "",
                    icon: model.decoration || "",
                    sub: model.description || "",
                    url: model.url ? model.url.toString() : "",
                    favoriteId: model.favoriteId || "",
                    g: inner.g,
                    row: index
                })
            }
            onObjectAdded: rebuild.restart()
            onObjectRemoved: rebuild.restart()
        }
        onObjectAdded: rebuild.restart()
        onObjectRemoved: rebuild.restart()
    }
    Timer {
        id: rebuild
        // matches arrive one by one in the same moment: one rebuild for
        // all of them, before the next frame
        interval: 0
        onTriggered: {
            const groups = []
            for (let g = 0; g < groupRows.count; ++g) {
                const inner = groupRows.objectAt(g)
                const items = []
                for (let i = 0; inner && i < inner.count; ++i) {
                    const o = inner.objectAt(i)
                    if (o && o.entry.name !== "")
                        items.push(o.entry)
                }
                groups.push({ runner: results.backend.runnerIds[g], items: items })
            }
            results.groups = results.query.trim() === "" ? [] : Menu.groupResults(groups, 4)
            if (results.currentIndex < 0 || !results.rows[results.currentIndex] || !results.rows[results.currentIndex].item)
                results.currentIndex = results.firstItem(0, 1)
        }
    }
}
