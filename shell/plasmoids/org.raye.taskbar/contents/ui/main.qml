// org.raye.taskbar: the apps of the Raye taskbar. Pinned apps and open
// windows come from Plasma's tasks model (one button per app, pinned
// apps in place); the row itself is TaskBar.qml. Options are read from
// rayeshellrc through ShellSettings and followed live.
//
// Plasmashell's Meta+1...9 calls activateTaskAtIndex() on the applet that
// provides org.kde.plasma.multitasking: this one.
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.taskmanager as TaskManager
import org.raye.shell

import "taskbarlogic.js" as Logic

PlasmoidItem {
    id: root

    preferredRepresentation: fullRepresentation
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    Plasmoid.constraintHints: Plasmoid.CanFillArea
    Plasmoid.status: taskbarFocused ? PlasmaCore.Types.AcceptingInputStatus : PlasmaCore.Types.ActiveStatus
    // the taskbar is set up in Raye Settings, never in a Plasma dialog
    Plasmoid.hasConfigurationInterface: false
    Component.onCompleted: Plasmoid.removeInternalAction("alternatives")

    property bool taskbarFocused: false

    // the Start applet right before the taskbar centres the whole group;
    // without one the taskbar centres its own row
    readonly property var startApplet: {
        const applets = Plasmoid.containment ? Plasmoid.containment.applets : []
        for (let i = 0; i < applets.length; ++i) {
            if (applets[i] && applets[i].pluginName === "org.raye.start")
                return applets[i]
        }
        return null
    }

    function activateTaskAtIndex(index) {
        if (root.fullRepresentationItem)
            root.fullRepresentationItem.activateTaskAtIndex(index)
    }

    // --- tasks -------------------------------------------------------------
    TaskManager.VirtualDesktopInfo { id: virtualDesktopInfo }
    TaskManager.ActivityInfo { id: activityInfo }

    TaskManager.TasksModel {
        id: tasksModel

        // a taskbar on a second screen shows only the windows on it, as
        // "Show my taskbar apps on" asks; the pins are then on the main
        // taskbar only
        readonly property bool mainScreen: Plasmoid.containment ? Plasmoid.containment.screen <= 0 : true
        readonly property bool showPins: Logic.showPins(ShellSettings.multiDisplayApps, mainScreen)
        onShowPinsChanged: if (ready) updateLaunchers()

        // saved pins left out of the row: their app is not installed
        property var missingPins: []

        function wantedLaunchers() {
            missingPins = Logic.missingPins(ShellSettings.taskbarPinned, id => Launcher.isInstalled(id), launcherList)
            return showPins ? Logic.launchersForPinned(ShellSettings.taskbarPinned.filter(id => missingPins.indexOf(id) < 0)) : []
        }

        // Pins come and go one at a time: given a whole list again, the model
        // loses the button of an open app. Their order is taskOrder's.
        function updateLaunchers() {
            const wanted = wantedLaunchers()
            syncing = true
            for (const url of Array.from(launcherList)) {
                const id = Logic.desktopIdForLauncher(url)
                if (id !== "" && wanted.indexOf(Logic.launcherForDesktopId(id)) < 0)
                    requestRemoveLauncher(url)
            }
            const shown = Logic.launchersForPinned(Logic.pinnedForLaunchers(launcherList))
            for (const url of wanted) {
                if (shown.indexOf(url) < 0)
                    requestAddLauncher(url)
            }
            syncing = false
        }
        property bool syncing: false

        virtualDesktop: virtualDesktopInfo.currentDesktop
        screenGeometry: Plasmoid.containment ? Plasmoid.containment.screenGeometry : Qt.rect(0, 0, 0, 0)
        activity: activityInfo.currentActivity
        filterByVirtualDesktop: true
        filterByActivity: true
        filterByScreen: ShellSettings.multiDisplayApps === "open"
                        || (ShellSettings.multiDisplayApps === "main-and-open" && !mainScreen)
        filterNotMinimized: false
        // Not true: on Wayland the model answers IsHidden with IsMinimized,
        // so a minimized window would leave the row and a click on its pin
        // would start a second copy of the app.
        filterHidden: false
        launchInPlace: true
        separateLaunchers: false
        hideActivatedLaunchers: true
        sortMode: TaskManager.TasksModel.SortManual
        groupMode: root.fullRepresentationItem && root.fullRepresentationItem.ungrouped
                   ? TaskManager.TasksModel.GroupDisabled : TaskManager.TasksModel.GroupApplications
        groupInline: false

        Component.onCompleted: {
            launcherList = wantedLaunchers()
            ready = true
        }
        property bool ready: false

        // a pin added or removed here (the jump list) goes back to
        // rayeshellrc; one changed elsewhere comes in above
        onLauncherListChanged: {
            // a taskbar without the pins never writes them
            if (!ready || syncing || !showPins)
                return
            const ids = Logic.pinsAfter(Logic.pinnedForLaunchers(launcherList), ShellSettings.taskbarPinned, missingPins)
            if (!Logic.sameList(ids, ShellSettings.taskbarPinned))
                taskOrder.setPinned(ids)
        }

        onCountChanged: taskController.revision++
        onDataChanged: taskController.revision++
        onModelReset: taskController.revision++
    }

    // the row's order: the same on every bar, kept when a button is dropped
    TaskbarModel {
        id: taskOrder
        settings: ShellSettings
        sourceModel: tasksModel
    }

    // Plasma's panel is the bar: it takes the thickness of the look, unless
    // someone chose a height (Settings then sets it on the panel itself)
    property int givenHeight: 0
    function matchPanel(switched) {
        const panel = root.fullRepresentationItem ? root.fullRepresentationItem.Window.window : null
        if (!panel || panel.thickness === undefined)
            return
        const height = ShellSettings.barHeight
        if (switched && height === givenHeight)
            return
        const wanted = Logic.panelThickness(panel.thickness, height, switched, givenHeight)
        givenHeight = height
        if (wanted > 0)
            panel.thickness = wanted
    }

    // The bar's style and the order of its items are the person's choice in
    // Settings. At the start only a choice is applied: a bar arranged in
    // Plasma's own edit mode stays as it is.
    property string appliedStyle: "auto"
    property string appliedOrder: usualOrder
    readonly property string usualOrder: "start,apps,tray,quick,clock"
    property string appliedPosition: ""
    property var appliedAutoHide: undefined
    readonly property var locations: ({ bottom: PlasmaCore.Types.BottomEdge, top: PlasmaCore.Types.TopEdge,
                                        left: PlasmaCore.Types.LeftEdge, right: PlasmaCore.Types.RightEdge })
    function matchBar() {
        const panel = root.fullRepresentationItem ? root.fullRepresentationItem.Window.window : null
        if (!panel || panel.floating === undefined)
            return
        const style = ShellSettings.taskbarStyle
        if (style !== appliedStyle) {
            appliedStyle = style
            panel.floating = style === "floating"
        }
        const position = ShellSettings.position
        if (position !== appliedPosition) {
            // at the start the panel is where it was left
            if (appliedPosition !== "" && panel.location !== undefined)
                panel.location = locations[position]
            appliedPosition = position
        }
        const hides = ShellSettings.autoHide
        if (hides !== appliedAutoHide) {
            // 1 and 0: AutoHide and NormalPanel of Plasma's PanelView
            if (appliedAutoHide !== undefined && panel.visibilityMode !== undefined)
                panel.visibilityMode = hides ? 1 : 0
            appliedAutoHide = hides
        }
        const order = ShellSettings.taskbarOrder
        const arranged = Plasmoid.configuration.arrangedAs
        if (order.join() === appliedOrder && (!arranged || arranged === appliedOrder))
            return
        let bar = root.parent
        while (bar && typeof bar.reorderApplets !== "function")
            bar = bar.parent
        if (!bar)
            return
        const kinds = {}
        for (const applet of Plasmoid.containment.applets)
            kinds[applet.id] = applet.pluginName
        const now = String(Plasmoid.containment.configuration.AppletOrder).split(";").filter(id => id in kinds)
        // the panel puts an applet it has no place for at the end
        now.push(...Object.keys(kinds).filter(id => now.indexOf(id) < 0))
        appliedOrder = order.join()
        const wanted = Logic.appletOrder(now, kinds, order)
        if (!Logic.sameList(wanted, now))
            bar.reorderApplets(wanted)
        Plasmoid.configuration.arrangedAs = appliedOrder === usualOrder ? "" : appliedOrder
    }
    Connections {
        target: ShellSettings
        function onLookChanged() {
            Qt.callLater(root.matchPanel, true)
        }
        function onTaskbarChanged() {
            tasksModel.updateLaunchers()
            Qt.callLater(root.matchPanel, true)
            Qt.callLater(root.matchBar)
        }
    }

    // an app installed or removed: its pin comes back or goes
    Connections {
        target: Launcher
        function onAppsChanged() {
            tasksModel.updateLaunchers()
        }
    }

    QtObject {
        id: taskController

        property int revision: 0

        function index(i) {
            return tasksModel.makeModelIndex(taskOrder.sourceRow(i))
        }
        function data(i, role) {
            return tasksModel.data(index(i), role)
        }

        function counts() {
            const apps = {}
            const closed = []
            let grouped = 0
            let ungrouped = 0
            for (let i = 0; i < taskOrder.count; ++i) {
                const key = Logic.appKey(data(i, TaskManager.AbstractTasksModel.LauncherUrlWithoutIcon),
                                         data(i, TaskManager.AbstractTasksModel.AppId)) || ("#" + i)
                if (!apps[key]) {
                    apps[key] = true
                    ++grouped
                }
                const windows = Math.max(1, data(i, TaskManager.AbstractTasksModel.ChildCount) || 0)
                ungrouped += windows
                closed.push(...Array(windows).fill(!!data(i, TaskManager.AbstractTasksModel.IsLauncher)))
            }
            return { grouped: grouped, ungrouped: ungrouped, closed: closed }
        }

        function launch(i) { tasksModel.requestActivate(index(i)) }
        function newInstance(i) { tasksModel.requestNewInstance(index(i)) }
        function activate(i) { tasksModel.requestActivate(index(i)) }
        function minimize(i) { tasksModel.requestToggleMinimized(index(i)) }
        // where the button is on screen: minimizing a window shrinks it into
        // its taskbar button, restoring grows it back out of it
        function publishGeometry(i, item) {
            if (!item || !item.visible || item.width <= 0)
                return
            const p = item.mapToGlobal(0, 0)
            tasksModel.requestPublishDelegateGeometry(index(i), Qt.rect(p.x, p.y, item.width, item.height), item)
        }

        // the app's own .desktop id ("" for a window with none)
        function desktopId(i) {
            return Logic.desktopIdForLauncher(data(i, TaskManager.AbstractTasksModel.LauncherUrlWithoutIcon))
        }

        // the app of a button and its windows by their own ids, which stay
        // the same wherever the button moves (null: no such button)
        function taskAt(i) {
            if (i < 0 || i >= taskOrder.count)
                return null
            const windows = []
            const n = data(i, TaskManager.AbstractTasksModel.ChildCount) || 0
            if (!data(i, TaskManager.AbstractTasksModel.IsLauncher) && !data(i, TaskManager.AbstractTasksModel.IsStartup)) {
                for (let c = n > 0 ? 0 : -1; c < n; ++c) {
                    const idx = windowIndex(i, c)
                    windows.push({
                        id: String((tasksModel.data(idx, TaskManager.AbstractTasksModel.WinIdList) || [])[0] || ""),
                        pid: Number(tasksModel.data(idx, TaskManager.AbstractTasksModel.AppPid) || 0),
                        child: c
                    })
                }
            }
            return {
                app: Logic.appKey(data(i, TaskManager.AbstractTasksModel.LauncherUrlWithoutIcon),
                                  data(i, TaskManager.AbstractTasksModel.AppId)),
                windows
            }
        }

        // the windows behind a button, for the hover preview:
        // [{ title, icon, winId, active, child }] (child -1: the button itself)
        function windowsOf(i) {
            if (i < 0 || i >= taskOrder.count || data(i, TaskManager.AbstractTasksModel.IsLauncher))
                return []
            const one = (idx, child) => ({
                title: String(tasksModel.data(idx, Qt.DisplayRole) || ""),
                icon: tasksModel.data(idx, Qt.DecorationRole),
                winId: (tasksModel.data(idx, TaskManager.AbstractTasksModel.WinIdList) || [])[0] || "",
                active: !!tasksModel.data(idx, TaskManager.AbstractTasksModel.IsActive),
                child
            })
            const n = data(i, TaskManager.AbstractTasksModel.ChildCount) || 0
            if (n <= 0)
                return [one(index(i), -1)]
            const out = []
            for (let c = 0; c < n; ++c)
                out.push(one(windowIndex(i, c), c))
            return out
        }
        function windowIndex(i, child) {
            return child < 0 ? index(i) : tasksModel.makeModelIndex(taskOrder.sourceRow(i), child)
        }
        function activateWindow(i, child) { tasksModel.requestActivate(windowIndex(i, child)) }
        function closeWindow(i, child) { tasksModel.requestClose(windowIndex(i, child)) }
        // "End task": stop the app's process (only when Settings allows it)
        function endTask(i, pid) {
            if (pid > 1 && ShellSettings.endTask)
                Launcher.endProcess(pid)
        }
        function openUrls(i, urls) { tasksModel.requestOpenUrls(index(i), urls) }

        readonly property int audioRevision: appAudio.item ? appAudio.item.revision : 0
        property var pidMatched: ({})

        function audioStreams(i) {
            if (!appAudio.item || i < 0 || i >= taskOrder.count)
                return []
            const n = data(i, TaskManager.AbstractTasksModel.ChildCount) || 0
            const pids = []
            for (let c = -1; c < n; ++c) {
                const pid = Number(tasksModel.data(windowIndex(i, c), TaskManager.AbstractTasksModel.AppPid) || 0)
                if (pid > 0 && pids.indexOf(pid) < 0)
                    pids.push(pid)
            }
            return Logic.streamsOf(appAudio.item.streams(), {
                appId: String(data(i, TaskManager.AbstractTasksModel.AppId) || ""),
                appName: String(data(i, TaskManager.AbstractTasksModel.AppName) || ""),
                pids
            }, pid => Launcher.parentPid(pid), pidMatched)
        }
        function audioOf(i) {
            return appAudio.item ? Logic.audioState(audioStreams(i), appAudio.item.normalVolume) : null
        }
        function setVolume(i, percent) {
            for (const stream of audioStreams(i)) {
                stream.setVolume(Logic.streamVolume(percent, appAudio.item.normalVolume))
                if (percent > 0 && stream.muted)
                    stream.setMuted(false)
            }
        }
        function toggleMute(i) {
            const streams = audioStreams(i)
            const muted = streams.every(s => s.muted)
            for (const stream of streams)
                stream.setMuted(!muted)
        }

        function cycle(i) {
            const n = data(i, TaskManager.AbstractTasksModel.ChildCount) || 0
            let active = -1
            for (let c = 0; c < n; ++c) {
                if (tasksModel.data(windowIndex(i, c), TaskManager.AbstractTasksModel.IsActive)) {
                    active = c
                    break
                }
            }
            const next = Logic.nextInGroup(n, active)
            if (next >= 0)
                tasksModel.requestActivate(windowIndex(i, next))
        }

        function move(from, to) { return taskOrder.move(from, to) }

        function isPinned(i) {
            return !!data(i, TaskManager.AbstractTasksModel.IsLauncher)
                || !!data(i, TaskManager.AbstractTasksModel.HasLauncher)
        }

        function togglePin(i) {
            const url = data(i, TaskManager.AbstractTasksModel.LauncherUrlWithoutIcon)
            if (!url)
                return
            if (isPinned(i))
                tasksModel.requestRemoveLauncher(url)
            else
                tasksModel.requestAddLauncher(url)
        }
    }

    Loader {
        id: appAudio
        source: "AppAudio.qml"
    }

    // --- badges: each app's own unread count ------------------------------
    //
    // These used to be notification counts: the number on an icon was
    // "how many of this app's notifications are still in the centre". It
    // was not a badge. Clearing the notification centre cleared every
    // badge while the mail was still unread, and reading a message in
    // the app left the badge where it was, because its notification was
    // still in the centre.
    //
    // They now come from com.canonical.Unity.LauncherEntry, where an
    // application publishes its OWN count -- what Telegram, Discord,
    // Thunderbird, Nextcloud and the GNOME/Elementary mail clients
    // already emit. LauncherEntryWatcher is the pipe; what the numbers
    // mean is decided in taskbarlogic.js.
    LauncherEntryWatcher {
        // only while badges are on: the option switches the watcher off,
        // it does not merely hide the circles
        active: ShellSettings.badges
        onActiveChanged: if (!active) root.badgeCounts = ({})
        onEntryUpdate: (appUri, properties) => {
            root.badgeCounts = Logic.applyLauncherEntry(root.badgeCounts, appUri, properties)
        }
        // the application is gone and will say nothing more: its badge
        // goes with it. A number nobody can clear sends someone into an
        // app to look for a message that is not there.
        onEntryGone: appUri => {
            root.badgeCounts = Logic.dropLauncherEntry(root.badgeCounts, appUri)
        }
    }
    property var badgeCounts: ({})

    // --- Meta+T ------------------------------------------------------------
    GlobalShortcut {
        name: "raye-focus-taskbar"
        text: i18nd("raye_shell_taskbar", "Move the focus to the taskbar")
        sequence: "Meta+T"
        onActivated: {
            root.taskbarFocused = true
            if (root.fullRepresentationItem)
                root.fullRepresentationItem.takeFocus()
        }
    }

    // the width the row wants and where the taskbar ends in the panel, for
    // the Start applet's centring (only written when they change)
    Timer {
        id: publishTimer
        interval: 200
        onTriggered: {
            const bar = root.fullRepresentationItem
            const end = bar && bar.Window.window ? Math.floor(bar.mapToItem(null, bar.width, 0).x) : 0
            if (Plasmoid.configuration.rowEnd !== end)
                Plasmoid.configuration.rowEnd = end
            const w = bar ? bar.wantedWidth : 0
            if (Plasmoid.configuration.rowWidth !== w)
                Plasmoid.configuration.rowWidth = w
        }
    }

    // right-click on the free space of the taskbar: what Windows offers
    // there. Plasma's own menu (its settings) never shows.
    // made the first time it opens
    Loader {
        id: taskbarMenuLoader
        active: false
        sourceComponent: PanelMenu {
            RayeMenuItem {
                text: i18nd("raye_shell_taskbar", "Task Manager")
                icon.name: "utilities-system-monitor"
                // Raye's own first, the KDE monitor only if it is not
                // there: raye-taskmanager is a package of its own and may
                // be absent. launch() rends false for a missing app and
                // nothing listens to Launcher.failed, so the fallback is
                // silent -- and a menu item that does nothing is worse
                // than one that is not shown.
                onTriggered: Launcher.launch("org.raye.taskmanager.desktop")
                             || Launcher.launch("org.kde.plasma-systemmonitor.desktop")
            }
            RayeMenuSeparator {}
            RayeMenuItem {
                text: i18nd("raye_shell_taskbar", "Taskbar settings")
                icon.name: "configure"
                onTriggered: Launcher.openSettings("personalization/taskbar")
            }
        }
    }

    fullRepresentation: TaskBar {
        id: taskBarItem
        Window.onWindowChanged: {
            Qt.callLater(root.matchPanel, false)
            Qt.callLater(root.matchBar)
        }
        Layout.fillWidth: true
        Layout.fillHeight: true
        // on a side of the screen the panel stacks the applets: the same
        // sizes, down instead of across
        Layout.minimumWidth: vertical ? 0 : ShellTokens.taskPitch
        Layout.minimumHeight: vertical ? ShellTokens.taskPitch : 0
        // not rowWidth: that one follows the width the panel gives
        Layout.preferredWidth: vertical ? -1 : buttonCount * ShellTokens.taskPitch
        Layout.preferredHeight: vertical ? buttonCount * ShellTokens.taskPitch : -1
        edge: BarEdge.of(Plasmoid.location, ShellSettings.position)

        model: taskOrder
        // not "controller: controller": inside TaskBar that name is its own
        // property, so the row would get nothing
        controller: taskController
        badgeCounts: root.badgeCounts
        groupedWithStart: root.startApplet !== null && Logic.startBeside(ShellSettings.taskbarOrder)
        fullRoom: groupedWithStart && !vertical && Plasmoid.configuration.rowFrom > 0
                  ? Math.max(0, Plasmoid.configuration.rowEnd - Plasmoid.configuration.rowFrom) : 0

        // the retro look: the icons and the clock stand on a lighter blue
        Loader {
            active: ShellTokens.retro && taskBarItem.edge === "bottom" && Logic.trayAfterApps(ShellSettings.taskbarOrder)
            x: parent.width
            height: parent.height
            sourceComponent: TrayPlate {}
        }

        onWantedWidthChanged: publishTimer.restart()
        onWidthChanged: publishTimer.restart()
        onXChanged: publishTimer.restart()
        onEscaped: root.taskbarFocused = false
        onEmptyMenuRequested: (x, y) => {
            taskbarMenuLoader.active = true
            taskbarMenuLoader.item.open(taskBarItem, x)
        }
        onActiveFocusChanged: if (!activeFocus) root.taskbarFocused = false
    }
}
