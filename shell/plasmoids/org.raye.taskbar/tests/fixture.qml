// A window holding the taskbar's row on a stand-in for Plasma's tasks
// model. The test adds tasks with add(), changes options with setOption()
// and reads what the row asked for in `calls`.
import QtQuick
import QtQuick.Window

Window {
    id: fixture

    property url uiDir
    property int barWidth: 1000
    property int barHeight: 48
    // the screen edge of the bar: on a side the window is a column
    property string edge: "bottom"
    property Item bar: loader.item
    property var calls: []
    // the night taskbar, so pictures taken from here look like the real one
    color: "#140f20"
    width: barWidth
    height: barHeight

    function add(task) {
        tasks.append(task)
        controller.revision++
    }
    // an app closed
    function remove(index) {
        tasks.remove(index)
        controller.revision++
    }
    // every button made again, as Hyprland's taskbar does
    function remake() {
        const all = []
        for (let i = 0; i < tasks.count; ++i)
            all.push(Object.assign({}, tasks.get(i)))
        tasks.clear()
        for (const t of all)
            tasks.append(t)
        controller.revision++
    }
    // as Plasma's model: a button for each window, or one for each app,
    // changed at once when the row asks
    property bool regroups: false
    readonly property bool ungrouped: regroups && bar !== null && bar.ungrouped
    onUngroupedChanged: {
        const all = []
        for (let i = 0; i < tasks.count; ++i) {
            const t = Object.assign({}, tasks.get(i))
            const before = all.find(other => other.AppId === t.AppId)
            if (!ungrouped && before)
                before.ChildCount = Math.max(1, before.ChildCount) + 1
            else if (ungrouped && t.ChildCount > 1)
                for (let c = 0; c < t.ChildCount; ++c)
                    all.push(Object.assign({}, t, { ChildCount: 0 }))
            else
                all.push(t)
        }
        tasks.clear()
        controller.revision++
        for (const t of all) {
            tasks.append(t)
            controller.revision++
        }
    }
    function setOption(key, value) {
        settings[key] = value
    }
    function setBadge(appKey, count) {
        const b = Object.assign({}, loader.item.badgeCounts)
        b[appKey] = count
        loader.item.badgeCounts = b
    }
    function button(index) {
        return loader.item.buttonAt(index)
    }

    ListModel { id: tasks }

    QtObject {
        id: settings
        property string alignment: "center"
        property string combine: "always"
        property string smallButtons: "never"
        property bool badges: true
        property bool flashing: true
        property bool windows10: false
        property bool windows7: false
        property bool retro: false
    }

    QtObject {
        id: controller
        property int revision: 0
        function record(what) {
            fixture.calls = fixture.calls.concat([what])
        }
        function counts() {
            const apps = {}
            const closed = []
            let grouped = 0, ungrouped = 0
            for (let i = 0; i < tasks.count; ++i) {
                const t = tasks.get(i)
                if (!apps[t.AppId]) { apps[t.AppId] = true; ++grouped }
                ungrouped += Math.max(1, t.ChildCount)
                closed.push(...Array(Math.max(1, t.ChildCount)).fill(t.IsLauncher))
            }
            return { grouped: grouped, ungrouped: ungrouped, closed: closed }
        }
        function launch(i) { record("launch " + i) }
        function newInstance(i) { record("newInstance " + i) }
        function activate(i) { record("activate " + i) }
        function minimize(i) { record("minimize " + i) }
        function cycle(i) { record("cycle " + i) }
        function openUrls(i, urls) { record("openUrls " + i) }
        function desktopId(i) { return "" }
        // one window per task, its id made from the app
        function app(i) { return i >= 0 && i < tasks.count ? tasks.get(i).AppId : "nothing" }
        function taskAt(i) {
            if (i < 0 || i >= tasks.count)
                return null
            const t = tasks.get(i)
            return { app: t.AppId, windows: t.IsLauncher ? [] : [{ id: "window of " + t.AppId, pid: 1000 + t.AppId.length, child: -1 }] }
        }
        function windowsOf(i) {
            return taskAt(i) === null ? [] : taskAt(i).windows.map(w => ({ title: app(i), icon: "", winId: w.id, active: false, child: w.child }))
        }
        function activateWindow(i, child) { record("activateWindow " + i + " " + child) }
        function closeWindow(i, child) { record("close " + app(i)) }
        function endTask(i, pid) { record("endTask " + app(i)) }
        function move(from, to) { record("move " + from + " " + to); tasks.move(from, to, 1) }
        function isPinned(i) { return tasks.get(i).IsLauncher }
        function togglePin(i) { record("togglePin " + app(i)) }
    }

    Loader {
        id: loader
        width: fixture.width
        height: fixture.height
        source: fixture.uiDir + "TaskBar.qml"
        onLoaded: {
            item.settings = settings
            item.edge = Qt.binding(() => fixture.edge)
            item.controller = controller
            item.model = tasks
        }
    }
}
