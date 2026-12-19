#include "ota_verify.h"
#include "dlog.h"

#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

namespace otaverify {

bool normalize(const String &in, String &out) {
  out = in;
  out.trim();
  out.toLowerCase();
  if (out.startsWith("sha256:")) out = out.substring(7);
  if (!out.length()) return true;
  if (out.length() != 64) return false;
  for (char c : out) {
    if (!isxdigit(c)) return false;
  }
  return true;
}

static String partitionSha256(const esp_partition_t *part, size_t size) {
  static uint8_t buf[1024];
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  for (size_t off = 0; off < size; off += sizeof(buf)) {
    size_t n = min(sizeof(buf), size - off);
    if (esp_partition_read(part, off, buf, n) != ESP_OK) break;
    mbedtls_sha256_update(&ctx, buf, n);
  }
  uint8_t sum[32];
  mbedtls_sha256_finish(&ctx, sum);
  mbedtls_sha256_free(&ctx);
  char hex[65];
  for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", sum[i]);
  return hex;
}

bool check(const String &expected, size_t size, String &err) {
  if (!expected.length()) return true;
  String sum = partitionSha256(esp_ota_get_boot_partition(), size);
  dlog::printf("ota: sha256 %s (expected %s)\n", sum.c_str(), expected.c_str());
  if (sum == expected) return true;
  esp_ota_set_boot_partition(esp_ota_get_running_partition());
  err = "SHA-256 mismatch, firmware discarded";
  return false;
}

}  // namespace otaverify
