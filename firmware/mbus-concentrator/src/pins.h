// Pin assignment, see hardware/kicad/m-bus-concentrator.kicad_sch
#pragma once

// ESP TX -> module TXD (module labels are host-side), ESP RX <- module RXD
static const int PIN_MBUS_TX = 12;
static const int PIN_MBUS_RX = 13;
static const int PIN_MBUS_OVERLOAD = 14;  // active low
static const int PIN_STATUS_LED = 18;        // on-board WS2812
