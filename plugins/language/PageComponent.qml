/*
 * This file is part of system-settings
 *
 * Copyright (C) 2013 Canonical Ltd.
 *
 * Contact: William Hua <william.hua@canonical.com>
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranties of
 * MERCHANTABILITY, SATISFACTORY QUALITY, or FITNESS FOR A PARTICULAR
 * PURPOSE.  See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

import QtQuick 2.12
import QtSystemInfo 5.5
import GSettings 1.0
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.Popups 1.3
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.Components.ListItems 1.3 as ListItem
import Lomiri.Settings.Menus 0.1 as Menus
import Lomiri.SystemSettings.LanguagePlugin 1.0
import Lomiri.Settings.Components 0.1 as LSC

ItemPage {
    id: root
    objectName: "languagePage"

    title: i18n.tr("Language & Text")
    flickable: scrollWidget

    InputDeviceManager {
        id: keyboardsModel
        filter: InputInfo.Keyboard
    }

    property bool externalKeyboardPresent: keyboardsModel.count > 0

    onPushedOntoStack: {
        if (pluginOptions && pluginOptions['subpage']) {
            switch (pluginOptions['subpage']) {
            case 'hw-keyboard-layouts':
                pageStack.addPageToNextColumn(
                    root, Qt.resolvedUrl('KeyboardLayouts.qml'), {
                    plugin: hwKeyboardPlugin,
                    currentLayoutsDraggable: true
                });
                break;
            case 'sw-keyboard-layouts':
                pageStack.addPageToNextColumn(
                    root, Qt.resolvedUrl('KeyboardLayouts.qml'), {
                    plugin: oskPlugin,
                    currentLayoutsDraggable: true
                });
                break;
            }
        }
    }

    LomiriLanguagePlugin {
        id: plugin
    }

    OnScreenKeyboardPlugin {
        id: oskPlugin
    }

    HardwareKeyboardPlugin {
        id: hwKeyboardPlugin
    }

    Component {
        id: displayLanguage

        DisplayLanguage {
            onLanguageChanged: function(newLanguage, oldLanguage) {
                PopupUtils.open(rebootNecessaryNotification, root, {
                    revertTo: oldLanguage
                })
            }
        }
    }

    Component {
        id: spellChecking

        SpellChecking {}
    }

    Component {
        id: rebootNecessaryNotification

        RebootNecessary {

            onReboot: {
                plugin.reboot();
            }
            onRevert: function(to) {
                plugin.currentLanguage = to;
                i18n.language = plugin.languageCodes[to]
            }
        }
    }

    GSettings {
        id: settings

        schema.id: "com.lomiri.keyboard.maliit"
    }

    GSettings {
        id: lomiriSettings
        schema.id: "com.lomiri.Shell"
    }

    // The keyboard button in Lomiri's panel, which brings the on-screen
    // keyboard up for the focused window, also one that never asks for it.
    GSettings {
        id: oskButtonSettings
        schema.id: "com.lomiri.Shell.OnScreenKeyboard"
    }

    Flickable {
        id: scrollWidget
        anchors.fill: parent
        contentHeight: contentItem.childrenRect.height
        boundsBehavior: contentHeight > root.height ?
                        Flickable.DragAndOvershootBounds :
                        Flickable.StopAtBounds
        /* Set the direction to workaround https://bugreports.qt-project.org/browse/QTBUG-31905
           otherwise the UI might end up in a situation where scrolling doesn't work */
        flickableDirection: Flickable.VerticalFlick

        Column {
            anchors.left: parent.left
            anchors.right: parent.right

            Menus.StandardMenu {
                iconSource: "image://theme/language-chooser"
                text: i18n.tr("Display language…")
                objectName: "displayLanguage"
                slots: Label {
                    objectName: "currentLanguage"
                    text: plugin.languageNames[plugin.currentLanguage]
                    elide: Text.ElideRight
                    opacity: enabled ? 1.0 : 0.5
                    SlotsLayout.position: SlotsLayout.Trailing
                }

                onClicked: PopupUtils.open(displayLanguage)
            }

            ListItem.Divider {}

            // Shown with or without a keyboard attached, as Android shows its
            // "Use on-screen keyboard" and physical keyboard settings, so both
            // can be set before the keyboard is connected.
            ListItem.Standard {
                text: i18n.tr("Show on-screen keyboard with an external keyboard")

                control: Switch {
                    property bool serverChecked: lomiriSettings.alwaysShowOsk
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: lomiriSettings.alwaysShowOsk = checked
                }
            }

            ListItem.ItemSelector {
                id: oskButtonSelector
                objectName: "oskSummonButton"
                text: i18n.tr("Keyboard button in the status bar")
                readonly property var values: ["never", "no-keyboard", "always"]
                model: [
                    i18n.tr("Don't show"),
                    i18n.tr("When no keyboard is attached"),
                    i18n.tr("Always show")
                ]
                expanded: false
                selectedIndex: Math.max(0, values.indexOf(oskButtonSettings.summonButton))
                onDelegateClicked: function(index) {
                    oskButtonSettings.summonButton = values[index]
                }
            }

            SettingsListItems.SingleValueProgression {
                text: externalKeyboardPresent ? i18n.tr("On-screen keyboard") :
                                                i18n.tr("Keyboard layouts")
                value: oskPlugin.keyboardLayoutsModel.subset.length == 1 ?
                       oskPlugin.keyboardLayoutsModel.superset[oskPlugin.keyboardLayoutsModel.subset[0]][0] :
                       oskPlugin.keyboardLayoutsModel.subset.length
                onClicked: pageStack.addPageToNextColumn(root, Qt.resolvedUrl("KeyboardLayouts.qml"), {
                    plugin: oskPlugin
                })
            }

            SettingsListItems.SingleValueProgression {
                text: i18n.tr("External keyboard")
                showDivider: false
                onClicked: pageStack.addPageToNextColumn(root, Qt.resolvedUrl("PageHardwareKeyboard.qml"))
            }

            ListItem.Divider {}
            
            SettingsListItems.SingleValueProgression {
                objectName: "oskTheme"
                
                readonly property variant model: [{name: i18n.tr("Ambiance"), value: "Ambiance"}
                        ,{name: i18n.tr("Suru Dark"), value: "SuruDark"}
                        ,{name: i18n.tr("Suru Black"), value: "SuruBlack"}
                        ,{name: i18n.tr("Just White"), value: "JustWhite"}
                        ,{name: i18n.tr("Just Black"), value: "JustBlack"}
                        ,{name: i18n.tr("Just Grey"), value: "JustGrey"}
                        ,{name: i18n.tr("Bordered White"), value: "BorderedWhite"}
                        ,{name: i18n.tr("Bordered Black"), value: "BorderedBlack"}
                        ,{name: i18n.tr("Bordered Grey"), value: "BorderedGrey"}
                    ]
                    
                text: externalKeyboardPresent ? i18n.tr("On-screen keyboard theme") :
                                                i18n.tr("Keyboard theme")
                value: model.find(function(data){return data.value === settings.theme}).name
                onClicked:
                    pageStack.addPageToNextColumn(root,
                        Qt.resolvedUrl("ThemeValues.qml"),
                        { title: text, themeModel: model } )
            }
            
            ListItem.Divider {}

            SettingsListItems.SingleValueProgression {
                visible: showAllUI

                text: i18n.tr("Spell checking")
                value: plugin.spellCheckingModel.subset.length == 1 ?
                       plugin.spellCheckingModel.superset[plugin.spellCheckingModel.subset[0]][0] :
                       plugin.spellCheckingModel.subset.length

                onClicked: pageStack.addPageToNextColumn(root, spellChecking)
            }

            ListItem.Standard {
                text: i18n.tr("Spell checking")

                control: Switch {
                    property bool serverChecked: settings.spellChecking
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.spellChecking = checked
                }
            }

            ListItem.Standard {
                text: i18n.tr("Auto correction")

                control: Switch {
                    property bool serverChecked: settings.autoCompletion
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.autoCompletion = checked
                }
            }

            ListItem.Standard {
                text: i18n.tr("Word suggestions")

                control: Switch {
                    property bool serverChecked: settings.predictiveText
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.predictiveText = checked
                }
            }

            ListItem.Divider {
            }

            ListItem.Standard {
                text: i18n.tr("Auto capitalization")

                control: Switch {
                    property bool serverChecked: settings.autoCapitalization
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.autoCapitalization = checked
                }
            }

            ListItem.Caption {
                text: i18n.tr("Turns on Shift to capitalize the first letter of each sentence.")
            }

            ListItem.ThinDivider {
            }

            ListItem.Standard {
                text: i18n.tr("Auto punctuation")

                control: Switch {
                    property bool serverChecked: settings.doubleSpaceFullStop
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.doubleSpaceFullStop = checked
                }
            }

            ListItem.Caption {
                /* TODO: update the string to mention quotes/brackets once the osk does that */
                text: i18n.tr("Inserts a period when you tap Space twice.")
            }

            ListItem.ThinDivider {
            }
            
            ListItem.Standard {
                text: i18n.tr("Key magnifier")

                control: Switch {
                    property bool serverChecked: settings.enableMagnifier
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.enableMagnifier = checked
                }
            }

            ListItem.Standard {
                text: i18n.tr("Keyboard sound")

                control: Switch {
                    property bool serverChecked: settings.keyPressFeedback
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.keyPressFeedback = checked
                }
            }

            ListItem.Standard {
                text: i18n.tr("Keyboard vibration")

                control: Switch {
                    property bool serverChecked: settings.keyPressHapticFeedback
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.keyPressHapticFeedback = checked
                }
            }

            Menus.SliderMenu {
                text: i18n.tr("Keyboard opacity")

                id: opacity
                objectName: "opacity"
                function formatValue(v) { return v * 100 }
                minimumValue: 0.5
                maximumValue: 1
                value: settings.opacity
                live: true

                property real serverValue: settings.opacity
                LSC.ServerPropertySynchroniser {
                    userTarget: opacity
                    userProperty: "value"
                    serverTarget: opacity
                    serverProperty: "serverValue"
                    maximumWaitBufferInterval: 16

                    onSyncTriggered: (value) => settings.opacity = value
                }
            }

            ListItem.Divider {
            }

            ListItem.Standard {
                text: i18n.tr("Tablet layout")

                control: Switch {
                    property bool serverChecked: settings.tabletLayout
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.tabletLayout = checked
                }
            }

            ListItem.Caption {
                text: i18n.tr("On a tablet, backspace ends the first row, enter the second, and Shift is at both ends of the third, with keys to hide the keyboard and for symbols at the right.")
            }

            ListItem.ThinDivider {
            }

            ListItem.Standard {
                text: i18n.tr("Number row")

                control: Switch {
                    property bool serverChecked: settings.numberRow
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.numberRow = checked
                }
            }

            ListItem.Caption {
                text: i18n.tr("Shows 1 to 0 above the letters. Long-press a digit for its symbol.")
            }

            ListItem.ThinDivider {
            }

            ListItem.Standard {
                text: i18n.tr("Toolbar")

                control: Switch {
                    property bool serverChecked: settings.toolbar
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.toolbar = checked
                }
            }

            ListItem.Caption {
                text: i18n.tr("Shows settings, paste, the cursor pad, split and hide buttons above the keys when there are no word suggestions.")
            }

            ListItem.ThinDivider {
            }

            ListItem.Standard {
                text: i18n.tr("Slide the space bar to move the cursor")

                control: Switch {
                    property bool serverChecked: settings.spaceSwipeCursor
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.spaceSwipeCursor = checked
                }
            }

            ListItem.ThinDivider {
            }

            ListItem.Standard {
                text: i18n.tr("Slide backspace to delete words")

                control: Switch {
                    property bool serverChecked: settings.backspaceSwipeDelete
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.backspaceSwipeDelete = checked
                }
            }

            ListItem.Caption {
                text: i18n.tr("Slide left from the backspace key to select words; lift to delete them.")
            }

            ListItem.ThinDivider {
            }

            ListItem.Standard {
                text: i18n.tr("PC keys row")

                control: Switch {
                    property bool serverChecked: settings.commandKeys
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.commandKeys = checked
                }
            }

            ListItem.Caption {
                text: i18n.tr("Esc, Tab, Ctrl, Alt, Fn (F1 to F12), Home, End, Page Up, Page Down and the arrows above the keys.")
            }

            ListItem.ThinDivider {
            }

            ListItem.Standard {
                text: i18n.tr("Split keyboard")

                control: Switch {
                    property bool serverChecked: settings.splitKeyboard
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: settings.splitKeyboard = checked
                }
            }

            ListItem.Caption {
                text: i18n.tr("In landscape on a tablet, the keys split into a left and a right half for typing with both thumbs.")
            }

            Menus.SliderMenu {
                text: i18n.tr("Keyboard height")

                id: keyboardHeight
                objectName: "keyboardHeight"
                function formatValue(v) { return Math.round(v * 100) + " %" }
                minimumValue: 0.6
                maximumValue: 1.5
                value: settings.heightScale
                live: false

                property real serverValue: settings.heightScale
                LSC.ServerPropertySynchroniser {
                    userTarget: keyboardHeight
                    userProperty: "value"
                    serverTarget: keyboardHeight
                    serverProperty: "serverValue"
                    maximumWaitBufferInterval: 16

                    // Steps of 5 %.
                    onSyncTriggered: (value) => settings.heightScale = Math.round(value * 20) / 20
                }
            }
        }
    }
}
