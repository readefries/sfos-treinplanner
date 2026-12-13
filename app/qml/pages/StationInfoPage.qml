import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All

    property string stationCode
    property var info: ({})
    property bool favourite: planner.favourites.indexOf(stationCode) >= 0
    readonly property string stationName: info.name !== undefined ? info.name : stationCode

    Component.onCompleted: {
        info = planner.stationInfo(stationCode)
        planner.loadFacilities(stationCode)
    }

    function alsoKnownAs() {
        var result = []
        var lists = [info.aliases || [], info.synonyms || []]
        var seen = {}
        seen[(page.stationName || "").toLowerCase()] = true
        for (var i = 0; i < lists.length; ++i) {
            for (var j = 0; j < lists[i].length; ++j) {
                var s = lists[i][j]
                if (!s)
                    continue
                var key = s.toLowerCase()
                if (seen[key])
                    continue
                seen[key] = true
                result.push(s)
            }
        }
        return result.join(", ")
    }

    function goToPlanner() {
        var p = pageStack.find(function(pg) { return pg.objectName === "plannerPage" })
        if (p)
            pageStack.pop(p)
        else
            pageStack.pop()
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: page.favourite ? qsTr("Remove from favourites") : qsTr("Add to favourites")
                onClicked: {
                    planner.toggleFavourite(page.stationCode)
                    var i = page.info
                    i.favourite = planner.isFavourite(page.stationCode)
                    page.info = i
                }
            }
            MenuItem {
                text: qsTr("Disruptions")
                onClicked: pageStack.push(Qt.resolvedUrl("DisruptionsPage.qml"),
                                          {stationCode: page.stationCode, stationName: page.stationName})
            }
            MenuItem {
                text: qsTr("Departures")
                visible: page.info.hasDepartureTimes !== false
                onClicked: pageStack.push(Qt.resolvedUrl("DeparturesPage.qml"),
                                          {stationCode: page.stationCode, stationName: page.stationName})
            }
            MenuItem {
                text: qsTr("Plan to here")
                onClicked: {
                    planner.setTo(page.stationCode, page.stationName)
                    page.goToPlanner()
                }
            }
            MenuItem {
                text: qsTr("Plan from here")
                onClicked: {
                    planner.setFrom(page.stationCode, page.stationName)
                    page.goToPlanner()
                }
            }
        }

        PushUpMenu {
            visible: !!page.info.websiteUrl || !!page.info.mapUrl
            MenuItem {
                text: qsTr("Open on ns.nl")
                visible: !!page.info.websiteUrl
                onClicked: Qt.openUrlExternally(page.info.websiteUrl)
            }
            MenuItem {
                text: qsTr("Show on map")
                visible: !!page.info.mapUrl
                onClicked: Qt.openUrlExternally(page.info.mapUrl)
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingSmall

            PageHeader {
                title: page.stationName
                description: page.info.stationTypeText !== undefined ? page.info.stationTypeText : ""
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: page.info.code === undefined
                text: qsTr("Unknown station")
                color: Theme.errorColor
            }

            Row {
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingSmall
                visible: page.favourite

                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    source: "image://theme/icon-s-favorite?" + Theme.highlightColor
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Favourite station")
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.highlightColor
                }
            }

            Label {
                id: akaLabel
                property string names: page.alsoKnownAs()
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: names !== ""
                text: qsTr("Also known as: %1").arg(names)
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
            }

            DetailItem {
                label: qsTr("Code")
                value: page.info.code !== undefined ? page.info.code : page.stationCode
            }

            DetailItem {
                label: qsTr("Tracks")
                visible: value !== ""
                value: page.info.tracks ? page.info.tracks.join(", ") : ""
            }

            DetailItem {
                label: qsTr("Travel assistance")
                visible: page.info.hasTravelAssistance !== undefined
                value: page.info.hasTravelAssistance ? qsTr("Yes") : qsTr("No")
            }

            SectionHeader {
                text: qsTr("Facilities")
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
                running: planner.facilities.loading
                visible: running
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: !planner.facilities.loading && planner.facilities.error !== ""
                text: planner.facilities.error
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: !planner.facilities.loading && planner.facilities.error === ""
                         && planner.facilities.count === 0
                text: qsTr("No facilities known for this station")
                wrapMode: Text.Wrap
                color: Theme.secondaryHighlightColor
            }

            Repeater {
                model: planner.facilities

                delegate: Column {
                    width: column.width

                    SectionHeader {
                        visible: model.firstInCategory
                        text: model.category
                    }

                    BackgroundItem {
                        id: facilityItem
                        width: parent.width
                        height: facilityContent.height + 2 * Theme.paddingMedium
                        enabled: model.url !== ""
                        onClicked: Qt.openUrlExternally(model.url)

                        Column {
                            id: facilityContent
                            x: Theme.horizontalPageMargin
                            width: parent.width - 2 * Theme.horizontalPageMargin
                            anchors.verticalCenter: parent.verticalCenter

                            Item {
                                width: parent.width
                                height: nameLabel.height

                                Label {
                                    id: nameLabel
                                    anchors.left: parent.left
                                    anchors.right: openLabel.left
                                    anchors.rightMargin: Theme.paddingMedium
                                    text: model.name
                                    truncationMode: TruncationMode.Fade
                                    color: facilityItem.highlighted ? Theme.highlightColor : Theme.primaryColor
                                }

                                Label {
                                    id: openLabel
                                    anchors.right: parent.right
                                    anchors.verticalCenter: nameLabel.verticalCenter
                                    font.pixelSize: Theme.fontSizeSmall
                                    text: model.openState === "Yes" ? qsTr("Open")
                                          : (model.openState === "No" ? qsTr("Closed") : "")
                                    color: model.openState === "Yes" ? Theme.highlightColor : Theme.secondaryColor
                                }
                            }

                            Label {
                                width: parent.width
                                visible: text !== ""
                                text: model.description
                                truncationMode: TruncationMode.Fade
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: facilityItem.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                            }

                            Label {
                                width: parent.width
                                visible: text !== ""
                                text: {
                                    var parts = []
                                    if (model.openingText !== "")
                                        parts.push(model.openingText)
                                    if (model.todayHours !== "")
                                        parts.push(qsTr("Today %1").arg(model.todayHours))
                                    return parts.join(" · ")
                                }
                                wrapMode: Text.Wrap
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: facilityItem.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                            }

                            Label {
                                width: parent.width
                                visible: model.rentalBikes >= 0
                                text: qsTr("%n OV-fiets(en) available", "", model.rentalBikes)
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: model.rentalBikes > 0 ? Theme.highlightColor : Theme.secondaryColor
                            }
                        }
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
