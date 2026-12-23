// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import org.raye.ui

TestCase {
    name: "RayeUiShapes"

    function test_the_persons_corners_win_over_every_look() {
        verify(Tokens.lookFollowsShell, "plugin not loaded")
        for (const look of ["windows10", "windows11", "windows7"]) {
            Tokens.forceLook = look
            compare(Tokens.radiusControl, 6)
            compare(Tokens.radiusOverlay, 12)
            compare(Tokens.menuRadius, 12)
            compare(Tokens.radiusCard, 12)
        }
    }

    function test_opacity_changes_only_what_is_see_through() {
        fuzzyCompare(Tokens.acrylicTaskbar.a, 0.6, 0.01)
        fuzzyCompare(Tokens.acrylicTint.a, 0.6, 0.01)
        compare(Tokens.acrylicTintSolid.a, 1)
        // a whole window stays readable
        fuzzyCompare(Tokens.windowOpacity, 0.8, 0.001)
    }

    function test_density_never_makes_a_dense_look_taller() {
        Tokens.forceLook = "windows11"
        compare(Tokens.sizeMenuItem, 26)
        compare(Tokens.sizeControlHeight, 28)
        Tokens.forceLook = "windows7"
        compare(Tokens.sizeMenuItem, 24)
    }
}
