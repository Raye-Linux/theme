# Looks

A look is one folder of plain data: `looks/<id>/look.json`, installed as
`/usr/share/raye/looks/<id>/look.json`. It names only what differs from the
default look (`windows11`), which has no file and costs nothing to read.

- `name`: what Settings calls it, the same in every language. Settings lists
  every look with a `name`
- `like`: for a look that is not one of the first four, the one whose layout
  it takes (`windows10`: square, the taskbar at the left, Start with tiles).
  Every value of that look holds until the file says another. Its id is a word
  of `a-z`, `0-9` and `-`, and nothing else has to know it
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
- `barFace`: the row of buttons at the top of a window. `border` is the line
  below it and `light` the one above; in such a row the buttons under the
  pointer are `faceHover` and `facePressed`
- `faceRest`, `faceHover`, `facePressed`, `faceDisabled`: besides the buttons,
  the tabs that are not chosen, tools of which one is chosen (Paint) and the
  buttons at the top of Kirigami programs (Recorder, Emoji, Music). A look
  without `faceRest` has flat ones, and the accent along the top of the chosen tab
- `graphFace`: `{ "fill", "grid", "line", "border" }`, the graphs of Task Manager
- `tabsOnTop`: the pages of a program are tabs along the top

How the parts of a window are drawn. A program that does not know a key, or a
look that does not name it, stays as Raye is:

| Key | Values (Raye's own first) |
|---|---|
| `headingSize`, `headingWeight`, `headingColor` | title of a page: points, font weight, colour |
| `sectionSize`, `sectionWeight`, `sectionColor` | name over a group of rows |
| `rowStyle` | `card`, `flat` (nothing at rest), `line` (one list, thin lines) |
| `navStyle` | `pill`, `bar` (full height), `plain` (filled like a chosen menu row) |
| `switchStyle` | `pill`, `outline`, `check` |
| `sliderStyle` | `round`, `bar`, `key` (glossy) |
| `progressStyle`, `progressHeight` | `line`, `block`; pixels |
| `radioStyle` | `filled`, `ring` |
| `fieldFrame`, `buttonFrame` | width of the line around a field, and around a plain button under the pointer |
| `fillButton`, `fillButtonHover`, `fillButtonPressed` | fill of plain buttons, where it is not the one of the fields |
| `scrollStyle` | `line` (hides), `bar` (stays) |
| `tilesRise` | `true`, `false`: tiles rise under the pointer |

The window, the taskbar and Start of a look with large plain colours:

- `frame`: a flat window frame, `{ "width", "titleHeight", "centered",
  "closeFilled", "restDay", "restNight" }`: the accent around the window in use,
  the `rest` colour around the others. Without it: no frame, or the look's own
  (a look like `windows7` or `retro` always keeps the frame of that one)
- `barTint`, `startTint`: how much of the accent the taskbar and Start take, 0 to 1
- `startFull`: Start covers the screen; `tileFaces`: the colours its tiles take
  in turn, dark enough for white text

What a person chose for the shapes (rayeshellrc `[Shapes]`: `Corners` 0 to
200 %, `Opacity` 30 to 100 %, `Density` `compact` or `roomy`) goes over the
look. A missing key is the look's value.

Nothing here knows about KDE. Each desktop has a small reader that turns the
file into its own values. In QML it is `LookReader` of `org.raye.ui`.

Everything in these folders is drawn and chosen by Raye. No file, picture,
sound, font or logo of another system belongs here.
