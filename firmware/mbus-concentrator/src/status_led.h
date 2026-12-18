// RGB status LED (GPIO18): firmware update > overload > M-Bus traffic > WiFi state.
#pragma once

namespace statusled {
// Call often (loop, long-running handlers); rewrites the LED at most every 20 ms.
void tick();
}  // namespace statusled
