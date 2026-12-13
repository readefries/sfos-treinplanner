import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All

    property string title: qsTr("Choose station")
    property bool popOnPick: true

    signal stationPicked(string code, string name)

    Component.onCompleted: {
        planner.searchStations("")
        if (!planner.stationsLoaded)
            planner.loadStations(false)
    }

    onStatusChanged: {
        if (status === PageStatus.Active && listView.headerItem)
            listView.headerItem.searchField.forceActiveFocus()
    }

    SilicaListView {
        id: listView
        anchors.fill: parent
        model: planner.stations
        currentIndex: -1

        header: Column {
            property alias searchField: searchField
            width: listView.width

            PageHeader {
                title: page.title
            }

            SearchField {
                id: searchField
                width: parent.width
                placeholderText: qsTr("Search station")
                inputMethodHints: Qt.ImhNoPredictiveText
                focus: true
                onTextChanged: planner.searchStations(text)
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
            }
        }

        section.property: listView.headerItem && listView.headerItem.searchField.text === ""
                          && planner.favourites.length > 0 ? "favourite" : ""
        section.delegate: SectionHeader {
            text: section === "true" ? qsTr("Favourites") : qsTr("All stations")
        }

        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            menu: contextMenu

            onClicked: {
                page.stationPicked(model.code, model.name)
                if (page.popOnPick)
                    pageStack.pop()
            }

            Column {
                anchors.left: parent.left
                anchors.leftMargin: Theme.horizontalPageMargin
                anchors.right: favouriteIcon.visible ? favouriteIcon.left : parent.right
                anchors.rightMargin: favouriteIcon.visible ? Theme.paddingMedium : Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter

                Label {
                    width: parent.width
                    text: listView.headerItem && listView.headerItem.searchField.text !== ""
                          ? Theme.highlightText(model.name, listView.headerItem.searchField.text, Theme.highlightColor)
                          : model.name
                    textFormat: Text.StyledText
                    truncationMode: TruncationMode.Fade
                    color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    width: parent.width
                    text: (model.matchedName ? "\u201C" + model.matchedName + "\u201D · " : "")
                          + model.code + (model.country ? " · " + model.country : "")
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                    truncationMode: TruncationMode.Fade
                }
            }

            Image {
                id: favouriteIcon
                anchors.right: parent.right
                anchors.rightMargin: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                visible: model.favourite
                source: "image://theme/icon-s-favorite?"
                        + (item.highlighted ? Theme.highlightColor : Theme.primaryColor)
            }

            Component {
                id: contextMenu
                ContextMenu {
                    MenuItem {
                        text: model.favourite ? qsTr("Remove from favourites") : qsTr("Add to favourites")
                        onClicked: {
                            var code = model.code
                            planner.toggleFavourite(code)
                        }
                    }
                    MenuItem {
                        text: qsTr("Station info")
                        onClicked: {
                            var code = model.code
                            pageStack.push(Qt.resolvedUrl("StationInfoPage.qml"), {stationCode: code})
                        }
                    }
                }
            }
        }

        ViewPlaceholder {
            enabled: planner.stationsLoaded && listView.count === 0
            text: qsTr("No stations found")
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: !planner.stationsLoaded && planner.busy
        visible: running
    }

    Label {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.horizontalPageMargin
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        visible: !planner.stationsLoaded && !planner.busy && planner.errorString !== ""
        text: planner.errorString
        color: Theme.errorColor
    }
}
