.pragma library
// The first and the last day of the Christmas hat, by the PC's own date
// (year, month, day), and the days its words change: "Merry Christmas",
// "Happy holidays" from the first of them, "Happy New Year" from the
// second. Start reads them here and the boot screen reads the
// same file (initramfs/scripts/init-top/raye-christmas): keep "const",
// name, "=" and number apart with one space, and nothing after the number.
const first = 20261224
const last = 20270101
const holidays = 20261227
const newYear = 20261231

function dayOf(date) {
    return date.getFullYear() * 10000 + (date.getMonth() + 1) * 100 + date.getDate()
}
function isOn(date) {
    const day = dayOf(date)
    return day >= first && day <= last
}
function wordsOf(date) {
    if (!isOn(date))
        return ""
    const day = dayOf(date)
    return day >= newYear ? "newYear" : day >= holidays ? "holidays" : "christmas"
}
