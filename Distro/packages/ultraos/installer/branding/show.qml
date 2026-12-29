/* What the installer shows while it copies: ULTRA OS's own wallpapers. */
import QtQuick 2.15
import calamares.slideshow 1.0

Presentation {
    id: presentation

    function onActivate() { timer.running = true }
    function onLeave() { timer.running = false }

    Timer {
        id: timer
        interval: 15000
        repeat: true
        onTriggered: presentation.goToNextSlide()
    }

    Rectangle {
        anchors.fill: parent
        color: "#1f2023"
        z: -1
    }

    Slide {
        Image { anchors.fill: parent; source: "slide-1.jpg"; fillMode: Image.PreserveAspectCrop }
    }
    Slide {
        Image { anchors.fill: parent; source: "slide-2.jpg"; fillMode: Image.PreserveAspectCrop }
    }
    Slide {
        Image { anchors.fill: parent; source: "slide-3.jpg"; fillMode: Image.PreserveAspectCrop }
    }
}
