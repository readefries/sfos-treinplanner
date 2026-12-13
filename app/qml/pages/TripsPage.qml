import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All

    function crowdText(c) {
        if (c === "LOW") return qsTr("Quiet")
        if (c === "MEDIUM") return qsTr("Fairly busy")
        if (c === "HIGH") return qsTr("Busy")
        return ""
    }

    function statusText(s) {
        if (s === "CANCELLED") return qsTr("Cancelled")
        if (s === "DISRUPTION") return qsTr("Disruption")
        if (s === "ALTERNATIVE_TRANSPORT") return qsTr("Alternative transport")
        if (s === "CHANGE_NOT_POSSIBLE") return qsTr("Transfer not possible")
        if (s === "MAINTENANCE") return qsTr("Maintenance")
        return s
    }

    SilicaListView {
        id: listView
        anchors.fill: parent
        model: planner.trips

        header: PageHeader {
            title: planner.fromName + " → " + planner.toName
            description: planner.lastUpdated !== "" ? qsTr("Updated %1").arg(planner.lastUpdated) : ""
        }

        PullDownMenu {
            busy: planner.busy
            MenuItem {
                text: qsTr("Earlier trips")
                enabled: !planner.busy && listView.count > 0
                onClicked: planner.earlierTrips()
            }
            MenuItem {
                text: qsTr("Refresh")
                enabled: !planner.busy
                onClicked: planner.refreshTrips()
            }
        }

        PushUpMenu {
            busy: planner.busy
            visible: listView.count > 0
            MenuItem {
                text: qsTr("Later trips")
                enabled: !planner.busy
                onClicked: planner.laterTrips()
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: content.height + 2 * Theme.paddingMedium

            onClicked: pageStack.push(Qt.resolvedUrl("TripDetailPage.qml"),
                                      {trip: planner.trips.get(index), tripIndex: index})

            Column {
                id: content
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter

                Item {
                    width: parent.width
                    height: timesLabel.height

                    Label {
                        id: timesLabel
                        anchors.left: parent.left
                        anchors.right: durationLabel.left
                        anchors.rightMargin: Theme.paddingMedium
                        textFormat: Text.StyledText
                        truncationMode: TruncationMode.Fade
                        font.strikeout: model.cancelled
                        color: model.cancelled ? Theme.errorColor
                                               : (item.highlighted ? Theme.highlightColor : Theme.primaryColor)
                        text: {
                            var red = Theme.errorColor
                            var t = model.departureTime
                            if (model.departureDelay > 0)
                                t += " <font color=\"" + red + "\">+" + model.departureDelay + "</font>"
                            t += " → " + model.arrivalTime
                            if (model.arrivalDelay > 0)
                                t += " <font color=\"" + red + "\">+" + model.arrivalDelay + "</font>"
                            return t
                        }
                    }

                    Label {
                        id: durationLabel
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: model.durationText
                        color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                }

                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                    text: {
                        var parts = []
                        parts.push(model.transfers === 0 ? qsTr("Direct")
                                                         : qsTr("%n transfer(s)", "", model.transfers))
                        if (model.products !== "")
                            parts.push(model.products)
                        if (model.departureTrack !== "")
                            parts.push(qsTr("Track %1").arg(model.departureTrack))
                        return parts.join(" · ")
                    }
                }

                Label {
                    width: parent.width
                    visible: model.status !== "NORMAL" && model.status !== ""
                    text: page.statusText(model.status)
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.errorColor
                }

                Label {
                    width: parent.width
                    visible: text !== ""
                    text: page.crowdText(model.crowdForecast)
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
            }
        }

        ViewPlaceholder {
            enabled: !planner.busy && listView.count === 0
            text: planner.errorString !== "" ? planner.errorString : qsTr("No trips found")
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
