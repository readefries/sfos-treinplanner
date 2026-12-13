import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All

    property string stationCode
    property string stationName

    Component.onCompleted: planner.loadDisruptions(stationCode, stationName)

    function typeText(t) {
        if (t === "MAINTENANCE") return qsTr("Maintenance")
        if (t === "CALAMITY") return qsTr("Calamity")
        return qsTr("Disruption")
    }

    SilicaListView {
        id: listView
        anchors.fill: parent
        model: planner.disruptions
        spacing: Theme.paddingLarge

        header: PageHeader {
            title: qsTr("Disruptions")
            description: page.stationName
        }

        PullDownMenu {
            busy: planner.busy
            MenuItem {
                text: qsTr("Station info")
                visible: page.stationCode !== ""
                onClicked: pageStack.push(Qt.resolvedUrl("StationInfoPage.qml"), {stationCode: page.stationCode})
            }
            MenuItem {
                text: qsTr("Refresh")
                enabled: !planner.busy
                onClicked: planner.loadDisruptions(page.stationCode, page.stationName)
            }
        }

        delegate: Column {
            x: Theme.horizontalPageMargin
            width: listView.width - 2 * Theme.horizontalPageMargin
            spacing: Theme.paddingSmall

            Label {
                width: parent.width
                text: model.title
                wrapMode: Text.Wrap
                font.bold: true
                color: Theme.highlightColor
            }

            Label {
                width: parent.width
                text: page.typeText(model.type) + (model.active ? "" : " · " + qsTr("planned"))
                font.pixelSize: Theme.fontSizeExtraSmall
                color: model.type === "MAINTENANCE" ? Theme.secondaryHighlightColor : Theme.errorColor
            }

            Label {
                width: parent.width
                visible: text !== ""
                text: model.period
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Label {
                width: parent.width
                visible: text !== ""
                text: model.situation
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
            }

            Label {
                width: parent.width
                visible: model.cause !== ""
                text: qsTr("Cause: %1").arg(model.cause)
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Label {
                width: parent.width
                visible: model.additionalTravelTime !== ""
                text: model.additionalTravelTime
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Label {
                width: parent.width
                visible: model.alternativeTransport !== ""
                text: qsTr("Alternative transport: %1").arg(model.alternativeTransport)
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Label {
                width: parent.width
                visible: model.advice !== ""
                text: qsTr("Advice: %1").arg(model.advice)
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }
        }

        ViewPlaceholder {
            enabled: !planner.busy && listView.count === 0
            text: planner.errorString !== "" ? planner.errorString : qsTr("No disruptions")
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: planner.busy && listView.count === 0
        visible: running
    }
}
