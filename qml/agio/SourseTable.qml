// Copyright (C) 2024 Michael Torrie and the QtAgOpenGPS Dev Team
// SPDX-License-Identifier: GNU General Public License v3.0 or later
//
// Port selection table for AgIO serial/UDP port configuration
import QtQuick
import QtQuick.Controls
import AOG
import "../"

pragma ComponentBehavior: Bound

ListView {
    id: sourseTable
    clip: true
    onVisibleChanged: selectPortByName(portName)

    property int sortBy: 1
    property string portName: ""
    property string portBaud: ""
    property string currentType: ""

    onCurrentIndexChanged: {
        if (currentIndex >= 0 && currentIndex < portModel.count) {
            var item = portModel.get(currentIndex)
            currentType = item.portType
            currentFieldName = item.name
            portMenu.portName = item.name
            portMenu.portBaud = item.portParameter
        } else {
            currentType = ""
            currentFieldName = ""
        }
    }

    onSortByChanged: sort()

    function clear_selection() {
        currentIndex = -1
        currentFieldName = ""
        currentType = ""
    }

    function selectPortByName(name) {
        if (!name || name === "") {
            clear_selection()
            return false
        }
        for (var i = 0; i < portModel.count; i++) {
            var item = portModel.get(i)
            if (item.name === name) {
                currentIndex = i
                currentFieldName = item.name
                currentType = item.portType
                return true
            }
        }
        clear_selection()
        return false
    }

    function update_model() {
        portModel.clear()

        var ports = AgIOService.getAvailableSerialPorts()
        for (var i = 0; i < ports.length; i++) {
            portModel.append({
                index: i,
                name: ports[i],
                portType: "SERIAL",
                portParameter: "115200"
            })
        }

        sort()
    }

    function listModelSort(listModel, compare_function) {
        let indexes = [ ...Array(listModel.count).keys() ]

        indexes.sort( (a, b) => compare_function( listModel.get(a), listModel.get(b) ) )
        let sorted = 0

        while ( sorted < indexes.length && sorted === indexes[sorted] ) sorted++

        if ( sorted === indexes.length ) return

        for ( let i = sorted; i < indexes.length; i++ ) {
            listModel.move( indexes[i], listModel.count - 1, 1 )
            listModel.insert( indexes[i], { } )
        }

        listModel.remove( sorted, indexes.length - sorted )

        for( let j = 0; j < portModel.count ; j++) {
            portModel.get(j).index = j
        }
    }

    function sort() {
        if (sortBy === -1) {
            listModelSort( portModel, (a, b) => - a.name.localeCompare(b.name) )
        } else if (sortBy === 1) {
            listModelSort( portModel, (a, b) => a.name.localeCompare(b.name) )
        } else if (sortBy === 2) {
            listModelSort( portModel, (a, b) => - a.portType.localeCompare(b.portType) )
        } else if (sortBy === -2) {
            listModelSort( portModel, (a, b) => a.portType.localeCompare(b.portType) )
        } else if (sortBy === -3) {
            listModelSort( portModel, (a, b) => - a.portParameter.localeCompare(b.portParameter) )
        } else {
            listModelSort( portModel, (a, b) => a.portParameter.localeCompare(b.portParameter) )
        }

        currentIndex = -1
        currentFieldName = ""
    }

    property string currentFieldName: ""
    property int adjustWidth: -10

    keyNavigationEnabled: true

    model: portModel
    currentIndex: -1
    focus: true
    headerPositioning: ListView.OverlayHeader

    header: Row {
        z: 2
        spacing: 0

        Rectangle {
            width: sourseTable.width * 0.5
            height: 35
            border.color: "black"
            border.width: 1
            color: "white"

            Text {
                id: nameHeaderText
                anchors.fill: parent
                anchors.margins: 5
                text: qsTr("Port name")
                font.pixelSize: 20
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (Math.abs(sourseTable.sortBy) !== 1) {
                        sourseTable.sortBy = 1
                    } else {
                        sourseTable.sortBy = -sourseTable.sortBy
                    }
                }
            }
        }

        Rectangle {
            width: sourseTable.width * 0.25
            height: 35
            border.color: "black"
            border.width: 1
            color: "white"

            Text {
                anchors.fill: parent
                anchors.margins: 5
                text: qsTr("Type")
                font.pixelSize: 20
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (Math.abs(sourseTable.sortBy) !== 2) {
                        sourseTable.sortBy = 2
                    } else {
                        sourseTable.sortBy = -sourseTable.sortBy
                    }
                }
            }
        }

        Rectangle {
            width: sourseTable.width * 0.25 - 10
            height: 35
            border.color: "black"
            border.width: 1
            color: "white"

            Text {
                anchors.fill: parent
                anchors.margins: 5
                text: qsTr("Baud Rate")
                font.pixelSize: 20
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (Math.abs(sourseTable.sortBy) !== 3) {
                        sourseTable.sortBy = 3
                    } else {
                        sourseTable.sortBy = -sourseTable.sortBy
                    }
                }
            }
        }
    }

    spacing: 2

    delegate: Rectangle {
        id: fieldDelegate
        height: 40
        implicitWidth: sourseTable.width + sourseTable.adjustWidth

        required property string portParameter
        required property string portType
        required property string name
        required property int index

        color: ListView.isCurrentItem ? "light blue" : "light grey"

        Text {
            id: fieldName
            anchors.left: parent.left
            anchors.leftMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.5

            text: fieldDelegate.name
            elide: Text.ElideRight
            font.pixelSize: 18
            verticalAlignment: Text.AlignVCenter
        }

        Text {
            anchors.left: fieldName.right
            anchors.leftMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.2

            id: portTypeArea
            text: fieldDelegate.portType
            font.pixelSize: 16
            verticalAlignment: Text.AlignVCenter
        }

        MouseArea {
            anchors.left: parent.left
            anchors.leftMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.5
            height: 35
            z: 0
            onClicked: {
                sourseTable.currentIndex = fieldDelegate.index
                sourseTable.currentFieldName = fieldDelegate.name
                portMenu.portName = fieldDelegate.name
            }
        }

        MouseArea {
            anchors.left: parent.left
            anchors.leftMargin: parent.width * 0.5
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.25
            height: 35
            z: 0
            onClicked: {
                sourseTable.currentIndex = fieldDelegate.index
                sourseTable.currentFieldName = fieldDelegate.name
            }
        }

        ComboBox {
            id: baudRate
            anchors.right: parent.right
            anchors.rightMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            height: 30
            width: parent.width * 0.25 - 15
            font.pixelSize: 14

            model: ["9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"]

            currentIndex: {
                var index = model.indexOf(fieldDelegate.portParameter)
                return index !== -1 ? index : 4
            }

            background: Rectangle {
                color: fieldDelegate.ListView.isCurrentItem ? "light blue" : "white"
                radius: 3
                border.color: "#888"
                border.width: 1
            }

            onActivated: {
                portModel.setProperty(fieldDelegate.index, "portParameter", model[currentIndex])
                sourseTable.currentIndex = fieldDelegate.index
                sourseTable.currentFieldName = fieldDelegate.name
                portMenu.portBaud = model[currentIndex]
            }

            Component.onCompleted: {
                if (fieldDelegate.name === sourseTable.portName) {
                    var idx = model.indexOf(sourseTable.portBaud)
                    if (idx >= 0) {
                        currentIndex = idx
                    }
                }
            }
        }
    }

    ListModel {
        id: portModel
    }

    Component.onCompleted: update_model()
}
