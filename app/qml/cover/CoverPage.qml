import QtQuick 2.0
import Sailfish.Silica 1.0

CoverBackground {
    Column {
        anchors {
            top: parent.top
            topMargin: Theme.paddingLarge
            left: parent.left
            right: parent.right
            leftMargin: Theme.paddingLarge
            rightMargin: Theme.paddingLarge
        }
        spacing: Theme.paddingMedium

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            source: "/usr/share/icons/hicolor/86x86/apps/harbour-reisplanner.png"
            width: Theme.iconSizeMedium
            height: Theme.iconSizeMedium
            sourceSize.width: width
            sourceSize.height: height
            visible: status === Image.Ready
        }

        Label {
            width: parent.width
            text: planner.coverTitle !== "" ? planner.coverTitle : qsTr("Reisplanner")
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSizeMedium
            color: Theme.highlightColor
        }

        Label {
            width: parent.width
            text: planner.coverText
            visible: text !== ""
            wrapMode: Text.Wrap
            maximumLineCount: 6
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSizeSmall
            color: Theme.secondaryColor
        }
    }

    CoverActionList {
        enabled: planner.fromCode !== "" && planner.toCode !== "" && planner.hasApiKey
        CoverAction {
            iconSource: "image://theme/icon-cover-refresh"
            onTriggered: planner.refreshTrips()
        }
    }
}
