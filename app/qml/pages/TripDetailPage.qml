import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All

    property var trip: ({})
    property int tripIndex: -1

    function delayText(d) {
        return d > 0 ? " <font color=\"" + Theme.errorColor + "\">+" + d + "</font>" : ""
    }

    function crowdText(c) {
        if (c === "LOW") return qsTr("Quiet")
        if (c === "MEDIUM") return qsTr("Fairly busy")
        if (c === "HIGH") return qsTr("Busy")
        return ""
    }

    function trackText(track, changed) {
        if (!track)
            return ""
        var t = qsTr("Track %1").arg(track)
        return changed ? "<b><font color=\"" + Theme.errorColor + "\">" + t + "</font></b>" : t
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            visible: page.tripIndex >= 0
            MenuItem {
                text: qsTr("Add to calendar")
                onClicked: {
                    planner.clearError()
                    var path = planner.exportTripToCalendar(page.tripIndex)
                    if (path !== "")
                        Qt.openUrlExternally("file://" + path)
                }
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: (trip.originName || "") + " → " + (trip.destinationName || "")
                description: (trip.departureTime || "") + " – " + (trip.arrivalTime || "")
                             + (trip.durationText ? " · " + trip.durationText : "")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: planner.errorString !== ""
                text: planner.errorString
                wrapMode: Text.Wrap
                color: Theme.errorColor
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: trip.cancelled === true || (trip.status !== undefined && trip.status !== "NORMAL")
                text: trip.cancelled ? qsTr("This trip is cancelled") : (trip.status || "")
                wrapMode: Text.Wrap
                color: Theme.errorColor
            }

            Repeater {
                model: trip.legs || []

                delegate: Column {
                    id: legColumn
                    property var leg: modelData
                    property color mainColor: leg.cancelled ? Theme.errorColor : Theme.primaryColor
                    property color subColor: leg.cancelled ? Theme.errorColor : Theme.secondaryColor
                    x: Theme.horizontalPageMargin
                    width: column.width - 2 * Theme.horizontalPageMargin
                    spacing: Theme.paddingSmall

                    Label {
                        width: parent.width
                        visible: !!leg.transferMessage
                        text: leg.transferMessage || ""
                        wrapMode: Text.Wrap
                        font.italic: true
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.secondaryColor
                    }

                    Label {
                        width: parent.width
                        textFormat: Text.StyledText
                        wrapMode: Text.Wrap
                        color: legColumn.mainColor
                        font.strikeout: leg.cancelled === true
                        text: "<b>" + (leg.originTime || "") + "</b>" + page.delayText(leg.originDelay)
                              + "  " + (leg.originName || "")
                              + (leg.originTrack ? "  · " + page.trackText(leg.originTrack, leg.originTrackChanged) : "")
                    }

                    Label {
                        x: Theme.paddingLarge
                        width: parent.width - x
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeSmall
                        color: legColumn.subColor
                        text: {
                            var parts = []
                            if (leg.lineNumber)
                                parts.push(leg.lineNumber)
                            var name = leg.categoryName || leg.name || ""
                            if (leg.direction)
                                name += " " + qsTr("to %1").arg(leg.direction)
                            if (name !== "")
                                parts.push(name)
                            var stops = leg.intermediateStops
                            if (stops !== undefined && stops !== null) {
                                var n = (typeof stops === "number") ? stops : stops.length
                                if (n > 0)
                                    parts.push(qsTr("%n stop(s)", "", n))
                            }
                            var c = page.crowdText(leg.crowdForecast)
                            if (c !== "")
                                parts.push(c)
                            if (leg.cancelled)
                                parts.push(qsTr("Cancelled"))
                            else if (leg.changePossible === false)
                                parts.push(qsTr("Transfer not possible"))
                            return parts.join(" · ")
                        }
                    }

                    Label {
                        width: parent.width
                        textFormat: Text.StyledText
                        wrapMode: Text.Wrap
                        color: legColumn.mainColor
                        font.strikeout: leg.cancelled === true
                        text: "<b>" + (leg.destinationTime || "") + "</b>" + page.delayText(leg.destinationDelay)
                              + "  " + (leg.destinationName || "")
                              + (leg.destinationTrack ? "  · " + page.trackText(leg.destinationTrack, leg.destinationTrackChanged) : "")
                    }

                    Item { width: 1; height: Theme.paddingMedium }
                }
            }

            SectionHeader {
                text: qsTr("Details")
                visible: priceItem.visible || punctualityItem.visible
            }

            DetailItem {
                id: priceItem
                label: qsTr("Price (2nd class, single)")
                visible: trip.priceInCents !== undefined && trip.priceInCents >= 0
                value: visible ? "€ " + (trip.priceInCents / 100).toFixed(2).replace(".", ",") : ""
            }

            DetailItem {
                id: punctualityItem
                label: qsTr("Punctuality")
                visible: trip.punctuality !== undefined && trip.punctuality >= 0
                value: visible ? Math.round(trip.punctuality) + "%" : ""
            }
        }

        VerticalScrollDecorator {}
    }
}
