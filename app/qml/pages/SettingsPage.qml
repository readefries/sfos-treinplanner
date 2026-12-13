import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: qsTr("Settings")
            }

            SectionHeader {
                text: qsTr("NS API key")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("This app uses the NS Reisinformatie API. Get a free key at https://apiportal.ns.nl by subscribing to the \"Ns-App\" product and paste the primary key below.")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Open NS API portal")
                onClicked: Qt.openUrlExternally("https://apiportal.ns.nl")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: planner.apiKeyFromEnvironment
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.highlightColor
                text: qsTr("Using NSAPI_KEY from the environment")
            }

            TextField {
                id: keyField
                width: parent.width
                label: qsTr("API key")
                placeholderText: qsTr("API key")
                text: planner.apiKey
                echoMode: TextInput.PasswordEchoOnEdit
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: {
                    planner.apiKey = text.trim()
                    focus = false
                }
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Save")
                enabled: keyField.text.trim() !== planner.apiKey
                onClicked: {
                    planner.apiKey = keyField.text.trim()
                    keyField.focus = false
                }
            }

            SectionHeader {
                text: qsTr("Stations")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Reload station list")
                enabled: planner.hasApiKey && !planner.busy
                onClicked: planner.loadStations(true)
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Small
                running: planner.busy
                visible: running
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: planner.errorString !== ""
                text: planner.errorString
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
            }
        }

        VerticalScrollDecorator {}
    }
}
