import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    objectName: "plannerPage"
    allowedOrientations: Orientation.All

    property bool leaveNow: true
    property date when: new Date()
    property bool arrive: false

    function pickStation(title, handler, popOnPick) {
        var p = pageStack.push(Qt.resolvedUrl("StationPickerPage.qml"),
                               {title: title, popOnPick: popOnPick === undefined ? true : popOnPick})
        p.stationPicked.connect(handler)
    }

    function formatDate(d) {
        return Qt.formatDate(d, Qt.DefaultLocaleLongDate)
    }

    function formatTime(d) {
        return Qt.formatTime(d, "HH:mm")
    }

    function plan() {
        planner.planTrip(leaveNow ? null : when, leaveNow ? false : arrive)
        pageStack.push(Qt.resolvedUrl("TripsPage.qml"))
    }

    function openStationPage(file, code, name) {
        if (code !== "") {
            pageStack.push(Qt.resolvedUrl(file), {stationCode: code, stationName: name})
        } else {
            pickStation(qsTr("Choose station"), function(c, n) {
                pageStack.replace(Qt.resolvedUrl(file), {stationCode: c, stationName: n})
            }, false)
        }
    }

    onStatusChanged: {
        if (status === PageStatus.Active)
            planner.refreshFavourites()
    }

    Timer {
        interval: 60000
        repeat: true
        running: page.status === PageStatus.Active && Qt.application.active
                 && planner.favourites.length > 0
        onTriggered: planner.refreshFavourites()
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: qsTr("Settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
            MenuItem {
                text: qsTr("Refresh favourites")
                visible: planner.favourites.length > 0
                onClicked: planner.refreshFavourites()
            }
            MenuItem {
                text: qsTr("Disruptions")
                onClicked: openStationPage("DisruptionsPage.qml", planner.fromCode, planner.fromName)
            }
            MenuItem {
                text: qsTr("Departures")
                onClicked: openStationPage("DeparturesPage.qml", planner.fromCode, planner.fromName)
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingSmall

            PageHeader {
                title: qsTr("Reisplanner")
            }

            Column {
                width: parent.width
                spacing: Theme.paddingMedium
                visible: !planner.hasApiKey

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    wrapMode: Text.Wrap
                    color: Theme.highlightColor
                    text: qsTr("An NS API key is required to plan trips. Enter one in the settings.")
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Open settings")
                    onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
                }
            }

            ValueButton {
                label: qsTr("From")
                value: planner.fromName !== "" ? planner.fromName : qsTr("Choose station")
                onClicked: page.pickStation(qsTr("From"), function(code, name) { planner.setFrom(code, name) })
            }

            ValueButton {
                label: qsTr("To")
                value: planner.toName !== "" ? planner.toName : qsTr("Choose station")
                onClicked: page.pickStation(qsTr("To"), function(code, name) { planner.setTo(code, name) })
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Swap")
                enabled: planner.fromCode !== "" || planner.toCode !== ""
                onClicked: planner.swapStations()
            }

            TextSwitch {
                text: qsTr("Leave now")
                checked: page.leaveNow
                onCheckedChanged: {
                    page.leaveNow = checked
                    if (!checked)
                        page.when = new Date()
                }
            }

            Column {
                width: parent.width
                visible: !page.leaveNow

                ComboBox {
                    label: qsTr("Search for")
                    currentIndex: page.arrive ? 1 : 0
                    menu: ContextMenu {
                        MenuItem { text: qsTr("Depart at") }
                        MenuItem { text: qsTr("Arrive at") }
                    }
                    onCurrentIndexChanged: page.arrive = (currentIndex === 1)
                }

                ValueButton {
                    label: qsTr("Date")
                    value: page.formatDate(page.when)
                    onClicked: {
                        var d = pageStack.push("Sailfish.Silica.DatePickerDialog", {date: page.when})
                        d.accepted.connect(function() {
                            var n = new Date(page.when.getTime())
                            n.setFullYear(d.date.getFullYear(), d.date.getMonth(), d.date.getDate())
                            page.when = n
                        })
                    }
                }

                ValueButton {
                    label: qsTr("Time")
                    value: page.formatTime(page.when)
                    onClicked: {
                        var d = pageStack.push("Sailfish.Silica.TimePickerDialog",
                                               {hour: page.when.getHours(), minute: page.when.getMinutes()})
                        d.accepted.connect(function() {
                            var n = new Date(page.when.getTime())
                            n.setHours(d.hour, d.minute, 0, 0)
                            page.when = n
                        })
                    }
                }
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Plan trip")
                enabled: planner.fromCode !== "" && planner.toCode !== "" && planner.hasApiKey
                onClicked: page.plan()
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: planner.errorString !== ""
                text: planner.errorString
                wrapMode: Text.Wrap
                color: Theme.errorColor
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader {
                text: qsTr("Favourites")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: planner.favourites.length === 0
                text: qsTr("Add favourite stations from the station picker or station info to see their next departures here.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
            }

            Item {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: Math.max(updatedLabel.height, favBusy.height)
                visible: planner.favourites.length > 0
                         && (planner.favouriteBoard.loading || planner.favouriteBoard.lastUpdated !== "")

                Label {
                    id: updatedLabel
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: planner.favouriteBoard.lastUpdated !== ""
                          ? qsTr("Updated %1").arg(planner.favouriteBoard.lastUpdated) : ""
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }

                BusyIndicator {
                    id: favBusy
                    anchors.right: updatedLabel.left
                    anchors.rightMargin: Theme.paddingSmall
                    anchors.verticalCenter: parent.verticalCenter
                    size: BusyIndicatorSize.ExtraSmall
                    running: planner.favouriteBoard.loading
                    visible: running
                }
            }

            Repeater {
                model: planner.favouriteBoard

                delegate: Column {
                    id: favStation
                    width: column.width

                    property string stationCode: model.code
                    property string stationName: model.name
                    property var departures: model.departures
                    property string error: model.error
                    property bool loading: model.loading

                    ListItem {
                        id: favHeader
                        width: parent.width
                        contentHeight: Theme.itemSizeSmall
                        onClicked: pageStack.push(Qt.resolvedUrl("DeparturesPage.qml"),
                                                  {stationCode: favStation.stationCode,
                                                   stationName: favStation.stationName})

                        menu: ContextMenu {
                            MenuItem {
                                text: qsTr("Station info")
                                onClicked: pageStack.push(Qt.resolvedUrl("StationInfoPage.qml"),
                                                          {stationCode: favStation.stationCode})
                            }
                            MenuItem {
                                text: qsTr("Plan from here")
                                onClicked: planner.setFrom(favStation.stationCode, favStation.stationName)
                            }
                            MenuItem {
                                text: qsTr("Plan to here")
                                onClicked: planner.setTo(favStation.stationCode, favStation.stationName)
                            }
                            MenuItem {
                                text: qsTr("Remove from favourites")
                                onClicked: {
                                    var code = favStation.stationCode
                                    planner.setFavourite(code, false)
                                }
                            }
                        }

                        Image {
                            id: favIcon
                            x: Theme.horizontalPageMargin
                            anchors.verticalCenter: parent.verticalCenter
                            source: "image://theme/icon-s-favorite?"
                                    + (favHeader.highlighted ? Theme.highlightColor : Theme.primaryColor)
                        }

                        Label {
                            anchors.left: favIcon.right
                            anchors.leftMargin: Theme.paddingSmall
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.horizontalPageMargin
                            anchors.verticalCenter: parent.verticalCenter
                            text: favStation.stationName
                            truncationMode: TruncationMode.Fade
                            color: favHeader.highlighted ? Theme.highlightColor : Theme.primaryColor
                        }
                    }

                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * Theme.horizontalPageMargin
                        visible: favStation.error !== ""
                        text: favStation.error
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.errorColor
                    }

                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * Theme.horizontalPageMargin
                        visible: favStation.error === "" && !favStation.loading
                                 && (!favStation.departures || favStation.departures.length === 0)
                        text: qsTr("No departures")
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                    }

                    Repeater {
                        model: favStation.departures

                        delegate: Item {
                            x: Theme.horizontalPageMargin
                            width: favStation.width - 2 * Theme.horizontalPageMargin
                            height: Math.max(depTime.height, depDirection.height) + Theme.paddingSmall

                            Label {
                                id: depTime
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                width: Theme.itemSizeLarge
                                textFormat: Text.StyledText
                                font.pixelSize: Theme.fontSizeSmall
                                font.strikeout: modelData.cancelled
                                color: modelData.cancelled ? Theme.errorColor : Theme.primaryColor
                                text: "<b>" + modelData.time + "</b>"
                                      + (modelData.delay > 0
                                         ? " <font color=\"" + Theme.errorColor + "\">+" + modelData.delay + "</font>" : "")
                            }

                            Label {
                                id: depDirection
                                anchors.left: depTime.right
                                anchors.leftMargin: Theme.paddingMedium
                                anchors.right: depTrack.left
                                anchors.rightMargin: Theme.paddingMedium
                                anchors.verticalCenter: parent.verticalCenter
                                text: ((modelData.lineNumber || modelData.category) ? (modelData.lineNumber || modelData.category) + " " : "") + modelData.direction
                                truncationMode: TruncationMode.Fade
                                font.pixelSize: Theme.fontSizeSmall
                                font.strikeout: modelData.cancelled
                                color: modelData.cancelled ? Theme.errorColor : Theme.primaryColor
                            }

                            Label {
                                id: depTrack
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.track ? qsTr("Track %1").arg(modelData.track) : ""
                                font.pixelSize: Theme.fontSizeSmall
                                font.bold: modelData.trackChanged
                                color: modelData.trackChanged ? Theme.errorColor : Theme.secondaryColor
                            }
                        }
                    }

                    Item {
                        width: parent.width
                        height: Theme.paddingMedium
                    }
                }
            }

            SectionHeader {
                text: qsTr("Recent trips")
                visible: planner.recentTrips.length > 0
            }

            Repeater {
                model: planner.recentTrips
                delegate: BackgroundItem {
                    width: column.width
                    enabled: planner.hasApiKey
                    onClicked: {
                        planner.setFrom(modelData.fromCode, modelData.fromName)
                        planner.setTo(modelData.toCode, modelData.toName)
                        page.plan()
                    }
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.fromName + " → " + modelData.toName
                        truncationMode: TruncationMode.Fade
                        color: highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
