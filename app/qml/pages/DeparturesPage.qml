import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All

    property string stationCode
    property string stationName

    Component.onCompleted: planner.loadDepartures(stationCode, stationName)

    Timer {
        interval: 30000
        repeat: true
        running: page.status === PageStatus.Active && Qt.application.active
        onTriggered: planner.refreshDepartures()
    }

    SilicaListView {
        id: listView
        anchors.fill: parent
        model: planner.departures

        header: PageHeader {
            title: page.stationName
            description: qsTr("Departures") + (planner.lastUpdated !== "" ? " · " + planner.lastUpdated : "")
        }

        PullDownMenu {
            busy: planner.busy
            MenuItem {
                text: planner.favourites.indexOf(page.stationCode) >= 0
                      ? qsTr("Remove from favourites") : qsTr("Add to favourites")
                onClicked: planner.toggleFavourite(page.stationCode)
            }
            MenuItem {
                text: qsTr("Station info")
                onClicked: pageStack.push(Qt.resolvedUrl("StationInfoPage.qml"), {stationCode: page.stationCode})
            }
            MenuItem {
                text: qsTr("Disruptions")
                onClicked: pageStack.push(Qt.resolvedUrl("DisruptionsPage.qml"),
                                          {stationCode: page.stationCode, stationName: page.stationName})
            }
            MenuItem {
                text: qsTr("Refresh")
                enabled: !planner.busy
                onClicked: planner.refreshDepartures()
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: content.height + 2 * Theme.paddingMedium

            Column {
                id: content
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter

                Item {
                    width: parent.width
                    height: Math.max(timeLabel.height, directionLabel.height)

                    Label {
                        id: timeLabel
                        anchors.left: parent.left
                        width: Theme.itemSizeLarge
                        textFormat: Text.StyledText
                        font.strikeout: model.cancelled
                        color: model.cancelled ? Theme.errorColor
                                               : (item.highlighted ? Theme.highlightColor : Theme.primaryColor)
                        text: "<b>" + model.timeText + "</b>"
                              + (model.delayMinutes > 0
                                 ? " <font color=\"" + Theme.errorColor + "\">+" + model.delayMinutes + "</font>" : "")
                    }

                    Label {
                        id: directionLabel
                        anchors.left: timeLabel.right
                        anchors.leftMargin: Theme.paddingMedium
                        anchors.right: trackLabel.left
                        anchors.rightMargin: Theme.paddingMedium
                        text: model.direction
                        truncationMode: TruncationMode.Fade
                        font.strikeout: model.cancelled
                        color: model.cancelled ? Theme.errorColor
                                               : (item.highlighted ? Theme.highlightColor : Theme.primaryColor)
                    }

                    Label {
                        id: trackLabel
                        anchors.right: parent.right
                        text: model.track !== "" ? qsTr("Track %1").arg(model.track) : ""
                        font.bold: model.trackChanged
                        color: model.trackChanged ? Theme.errorColor
                                                  : (item.highlighted ? Theme.highlightColor : Theme.primaryColor)
                    }
                }

                Label {
                    x: timeLabel.width + Theme.paddingMedium
                    width: parent.width - x
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                    text: {
                        var t = model.categoryName !== "" ? model.categoryName : model.category
                        if (model.trainName !== "" && model.trainName !== t)
                            t += (t !== "" ? " · " : "") + model.trainName
                        if (model.lineNumber !== "")
                            t = model.lineNumber + (t !== "" ? " · " : "") + t
                        return t
                    }
                }

                Label {
                    x: timeLabel.width + Theme.paddingMedium
                    width: parent.width - x
                    visible: model.route !== ""
                    text: qsTr("Via %1").arg(model.route)
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }

                Label {
                    x: timeLabel.width + Theme.paddingMedium
                    visible: model.cancelled
                    text: qsTr("Cancelled")
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.errorColor
                }

                Label {
                    x: timeLabel.width + Theme.paddingMedium
                    width: parent.width - x
                    visible: model.messages !== ""
                    text: model.messages
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryHighlightColor
                }
            }
        }

        ViewPlaceholder {
            enabled: !planner.busy && listView.count === 0
            text: planner.errorString !== "" ? planner.errorString : qsTr("No departures")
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
