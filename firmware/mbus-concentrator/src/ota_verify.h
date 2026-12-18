// SHA-256 check of a freshly written firmware slot (OTA upload or URL download).
#pragma once
#include <Arduino.h>

namespace otaverify {
// Accepts 64 hex digits, optionally prefixed "sha256:" (GitHub's asset digest), or "".
// out is lower-case hex without prefix. false if not empty and not a SHA-256.
bool normalize(const String &in, String &out);
// Call after Update.end(true): hashes the first `size` bytes of the new boot slot. On a
// mismatch the boot slot is switched back to the running firmware and false is returned.
// An empty expected hash always passes.
bool check(const String &expected, size_t size, String &err);
}  // namespace otaverify
