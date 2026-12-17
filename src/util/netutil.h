#pragma once

#include <QString>

namespace NetUtil {

// Returns the laptop's most likely local network address (for example
// "192.168.1.5"), or an empty string if it is not on any network.
QString bestLocalAddress();

} // namespace NetUtil
