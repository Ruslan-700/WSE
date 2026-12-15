#pragma once

#include <string>
#include <cstddef>

// Minimal MaxMind DB (MMDB) reader used to resolve the country of a querying
// IPv4 address. Only the country ISO code is exposed.
class WSEGeoIP
{
public:
	WSEGeoIP();
	~WSEGeoIP();

	bool Load(const std::string &path, std::string &error);
	void Unload();
	bool IsLoaded() const;
	// ipv4_host_order must be in host byte order (first octet in bits 31..24).
	bool LookupCountry(unsigned int ipv4_host_order, std::string &country_code) const;

private:
	struct Impl;
	Impl *m_impl;

	WSEGeoIP(const WSEGeoIP &);
	WSEGeoIP &operator=(const WSEGeoIP &);
};

bool WSEGeoIPIsPrivateIPv4(unsigned int ipv4_host_order);
std::string WSEGeoIPNormalizeLanguage(const std::string &language);
bool WSEGeoIPIsSupportedLanguage(const std::string &language);
std::string WSEGeoIPLanguageForCountry(const std::string &country_code);
// Safe UTF-8 aware truncation to at most max_bytes bytes.
std::string WSEGeoIPTruncateServerName(const std::string &name, size_t max_bytes, bool &truncated);
