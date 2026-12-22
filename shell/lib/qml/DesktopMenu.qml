// The menu of the desktop itself (a right-click where there is no icon).
// It only shows and asks: `desktop` holds the choices and does the work,
// and what it does not have is left out of the menu.
//
//   iconSize      "small", "medium" or "large"      autoArrange, alignToGrid,
//   sortBy        "name", "size", "type" or "date"  showIcons    true or false
//   canPaste, canUndo, undoText                     refresh(), paste(), undo(),
//   newItems      [{ id, text, icon }]              createNew(id), openTerminal()
//
//   menu.openAt(view, x, y)
import QtQuick
import org.raye.shell

Item {
    id: menu

    property var desktop: null
    readonly property bool opened: one.opened || two.opened
    // the level shown: "" for the menu, else "view", "sort" or "new"
    property string level: ""
    property var at: ({ item: null, x: 0, y: 0 })
    // The next level opens in the other window: the one just closed still
    // has its focus loss on the way, which would close it again.
    property PanelMenu shown: one

    function openAt(item, x, y) {
        at = { item: item, x: x, y: y }
        go("")
    }
    function close() { shown.close() }

    function go(to) {
        level = to
        shown.close()
        shown = shown === one ? two : one
        shown.clear()
        for (const r of entries()) {
            if (r.separator) {
                shown.addItem(line.createObject(null))
                continue
            }
            const item = rowItem.createObject(null, {
                text: r.level ? r.text + "  ›" : r.text, enabled: r.enabled !== false, "icon.name": r.icon || "",
                checkable: r.checked !== undefined, checked: r.checked === true
            })
            item.triggered.connect(() => menu.pick(r))
            shown.addItem(item)
        }
        shown.openAt(at.item, at.x, at.y)
    }

    function pick(row) {
        if (row.level !== undefined)
            go(row.level)
        else
            row.run()
    }

    // the rows of the level shown
    function entries() {
        const d = desktop || {}
        const has = name => d[name] !== undefined
        const groups = []
        const choice = (name, value, text) => ({ text: text, checked: d[name] === value, run: () => d[name] = value })
        const toggle = (name, text) => has(name) ? [{ text: text, checked: d[name], run: () => d[name] = !d[name] }] : []

        if (level === "view") {
            groups.push([{ text: i18nd("raye_shell_desktopmenu", "View"), icon: "go-previous", level: "" }])
            if (has("iconSize"))
                groups.push([choice("iconSize", "large", i18nd("raye_shell_desktopmenu", "Large icons")),
                             choice("iconSize", "medium", i18nd("raye_shell_desktopmenu", "Medium icons")),
                             choice("iconSize", "small", i18nd("raye_shell_desktopmenu", "Small icons"))])
            groups.push(toggle("autoArrange", i18nd("raye_shell_desktopmenu", "Auto arrange icons"))
                        .concat(toggle("alignToGrid", i18nd("raye_shell_desktopmenu", "Align icons to grid"))))
            groups.push(toggle("showIcons", i18nd("raye_shell_desktopmenu", "Show desktop icons")))
        } else if (level === "sort") {
            groups.push([{ text: i18nd("raye_shell_desktopmenu", "Sort by"), icon: "go-previous", level: "" }])
            groups.push([choice("sortBy", "name", i18nd("raye_shell_desktopmenu", "Name")),
                         choice("sortBy", "size", i18nd("raye_shell_desktopmenu", "Size")),
                         choice("sortBy", "type", i18nd("raye_shell_desktopmenu", "Item type")),
                         choice("sortBy", "date", i18nd("raye_shell_desktopmenu", "Date modified"))])
        } else if (level === "new") {
            groups.push([{ text: i18nd("raye_shell_desktopmenu", "New"), icon: "go-previous", level: "" }])
            groups.push(d.newItems.map(n => ({ text: n.text, icon: n.icon, run: () => d.createNew(n.id) })))
        } else {
            const first = []
            if (has("iconSize") || has("autoArrange") || has("alignToGrid") || has("showIcons"))
                first.push({ text: i18nd("raye_shell_desktopmenu", "View"), icon: "view-list-icons", level: "view" })
            if (has("sortBy"))
                first.push({ text: i18nd("raye_shell_desktopmenu", "Sort by"), icon: "view-sort", level: "sort" })
            if (has("refresh"))
                first.push({ text: i18nd("raye_shell_desktopmenu", "Refresh"), icon: "view-refresh", run: () => d.refresh() })
            groups.push(first)
            const edit = []
            if (has("canPaste"))
                edit.push({ text: i18nd("raye_shell_desktopmenu", "Paste"), icon: "edit-paste", enabled: d.canPaste, run: () => d.paste() })
            if (has("canUndo"))
                edit.push({ text: d.undoText || i18nd("raye_shell_desktopmenu", "Undo"), icon: "edit-undo", enabled: d.canUndo, run: () => d.undo() })
            groups.push(edit)
            if (has("newItems") && d.newItems.length > 0)
                groups.push([{ text: i18nd("raye_shell_desktopmenu", "New"), icon: "list-add", level: "new" }])
            groups.push([{ text: i18nd("raye_shell_desktopmenu", "Display settings"), icon: "video-display",
                           run: () => Launcher.openSettings("system/display") },
                         { text: i18nd("raye_shell_desktopmenu", "Personalize"), icon: "preferences-desktop-theme",
                           run: () => Launcher.openSettings("personalization/background") }])
            if (has("openTerminal"))
                groups.push([{ text: i18nd("raye_shell_desktopmenu", "Open in Terminal"), icon: "utilities-terminal", run: () => d.openTerminal() }])
        }

        const out = []
        for (const g of groups) {
            if (g.length > 0 && out.length > 0)
                out.push({ separator: true })
            out.push(...g)
        }
        return out
    }

    PanelMenu { id: one }
    PanelMenu { id: two }
    Component { id: rowItem; RayeMenuItem {} }
    Component { id: line; RayeMenuSeparator {} }
}
