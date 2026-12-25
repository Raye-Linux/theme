# Looks

A look is one folder of plain data: `looks/<id>/look.json`, installed as
`/usr/share/raye/looks/<id>/look.json`. It names only what differs from the
default look (`windows11`), which has no file and costs nothing to read.

- `sounds`: the sound theme of the look (a folder of `sounds/`); the default
  look's is `raye`
- `wallpaper`: the folder of `wallpaper/` the look brings; a picture the person
  chose stays. Without it: Raye by night, Raye-Lumen by day
- `values`: the same by day and by night
- `day`, `night`: on top of `values`

The names are those of `qml/org/raye/ui/Tokens.qml`. A colour is `#rrggbb` or
`#aarrggbb`. A face is `{ "stops": [top, upper, lower, bottom], "border": colour,
"light": colour, "text": colour }`: a glossy key, painted only where a look has it.

Lists, headings and pages of a program, each one as in Raye when it is missing:

- `listFace`, `listHoverFace`: faces of the chosen row and of the one under the
  pointer; `listRowHeight`: the height of a row
- `columnFace`, `columnHoverFace`, `columnLine`: column headings
- `statusHeight`, `statusFill`, `statusLine`: the line at the bottom of a window
- `graphFace`: `{ "fill", "grid", "line", "border" }`, the graphs of Task Manager
- `tabsOnTop`: the pages of a program are tabs along the top

What a person chose for the shapes (rayeshellrc `[Shapes]`: `Corners` 0 to
200 %, `Opacity` 30 to 100 %, `Density` `compact` or `roomy`) goes over the
look. A missing key is the look's value.

Nothing here knows about KDE. Each desktop has a small reader that turns the
file into its own values. In QML it is `LookReader` of `org.raye.ui`.

Everything in these folders is drawn and chosen by Raye. No file, picture,
sound, font or logo of another system belongs here.
