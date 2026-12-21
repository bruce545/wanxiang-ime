/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * SPDX-FileCopyrightText: Copyright 2026 Fcitx5 for Android Contributors
 */
package org.fcitx.fcitx5.android.input.bar

import org.fcitx.fcitx5.android.input.keyboard.KeyDef

internal enum class PasswordToolbarMode {
    NotPassword,
    NumberRow
}

internal enum class IdleToolbarContent {
    Clipboard,
    InlineSuggestion,
    NumberRow,
    Toolbar
}

/**
 * Whether the current keyboard layout already has its own dedicated 0-9 row. Custom skins
 * can include one at the top; in that case adding the password toolbar number row on top
 * would show two number rows at once.
 */
internal fun hasLayoutNumberRow(firstRow: List<KeyDef>): Boolean {
    val digits = firstRow.mapNotNull { key ->
        (key.appearance as? KeyDef.Appearance.Text)?.displayText?.trim()
    }.filter { it.length == 1 && it[0] in '0'..'9' }
    return digits.map { it[0] }.toSet().size == 10
}

/**
 * Resolves the password-specific number row shown after higher-priority clipboard and inline
 * suggestion content has been considered. Password fields never hide the normal toolbar:
 * without the number row they fall through to the regular toolbar like any other field.
 *
 * A layout that already supplies a dedicated number row must not receive a second toolbar row.
 */
internal fun resolvePasswordToolbarMode(
    isPasswordField: Boolean,
    showNumberRow: Boolean,
    isNumberLayout: Boolean,
    numberRowDismissed: Boolean,
    hasLayoutNumberRow: Boolean = false
): PasswordToolbarMode = when {
    isPasswordField && showNumberRow && !isNumberLayout && !numberRowDismissed &&
        !hasLayoutNumberRow -> PasswordToolbarMode.NumberRow
    else -> PasswordToolbarMode.NotPassword
}

internal fun resolveIdleToolbarContent(
    clipboardFresh: Boolean,
    inlineSuggestionPresent: Boolean,
    forceNumberRow: Boolean,
    passwordMode: PasswordToolbarMode
): IdleToolbarContent = when {
    clipboardFresh -> IdleToolbarContent.Clipboard
    inlineSuggestionPresent -> IdleToolbarContent.InlineSuggestion
    forceNumberRow || passwordMode == PasswordToolbarMode.NumberRow -> IdleToolbarContent.NumberRow
    else -> IdleToolbarContent.Toolbar
}
