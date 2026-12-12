#pragma once

#include <string>

namespace ge0
{
/**
 * Warning: ge0 mentions "base64" however it is not RFC4648 compliant.
 * It uses the A-Za-z0-9 plus -_ alphabet of base64url, but packs bits
 * into each character in a custom way (see below.)
 * 
 * The kMax constants cannot be changed without breaking cross-compatibility.
 */

/// How many output characters each ge0 point can use
inline static int constexpr kMaxPointBytes = 10;

/// The number of bits of precision per coordinate (30)
inline static int constexpr kMaxCoordBits = kMaxPointBytes * 3;

/**
 * Generates a short url.
 *
 * Each 6-bit lat/lon "Coordba64" "byte" interleaves
 * 3 bits of latitude and 3 bits of longitude within.
 *
 * URL format:
 *
 *          +------------------  1 byte: zoom level
 *          |+-------+---------  9 bytes: lat,lon
 *          ||       | +--+----  Variable number of bytes: point name
 *          ||       | |  |
 * comaps://ZCoordba64/Name
 */
std::string GenerateShortShowMapUrl(double lat, double lon, double zoomLevel, std::string const & name);

/**
 * Generates a comaps.at url.
 *
 * URL format:
 *
 *                   +------------------  1 byte: zoom level
 *                   |+-------+---------  9 bytes: lat,lon
 *                   ||       | +--+----  Variable number of bytes: point name
 *                   ||       | |  |
 * https://comaps.at/ZCoordba64/Name
 */
std::string GenerateHttpShowMapUrl(double lat, double lon, double zoomLevel, std::string const & name);

/**
 * Generates a geo: uri.
 *
 * - https://datatracker.ietf.org/doc/html/rfc5870
 * - https://developer.android.com/guide/components/intents-common#Maps
 * - https://developers.google.com/maps/documentation/urls/android-intents
 *
 * URL format:
 *
 *     +--------------------------------  lat
 *     |            +-------------------- lon
 *     |            |               +---- zoom
 *     |            |               | +-- url-encoded name
 *     |            |               | |
 *     |            |               | |
 * geo:54.683486138,25.289361259&z=14(Forto%20dvaras)
 */
std::string GenerateGeoUri(double lat, double lon, double zoom, std::string const & name);

// Exposed for testing.
char Base64Char(int x);
int LatToInt(double lat, int maxValue);
double LonIn180180(double lon);
int LonToInt(double lon, int maxValue);
void LatLonToString(double lat, double lon, char * s, size_t nBytes);
}  // namespace ge0
