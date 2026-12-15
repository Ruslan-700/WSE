// Unit tests and latency benchmark for WSE server-name localization helpers.
// Every query performs a full MMDB lookup.
// Build (from the repository root, in an MSVC developer prompt):
//   cl /nologo /EHsc /O2 /IWSELib /Fe:geoip_test.exe tests\geoip_test.cpp WSELib\WSEGeoIP.cpp
// Run:
//   geoip_test.exe [path-to-ip.mmdb]
// Default database path is WSE2/ip.mmdb.

#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

#include "WSEGeoIP.h"

namespace
{
	int g_failures = 0;

	void Check(bool condition, const char *name)
	{
		if (condition)
			printf("PASS: %s\n", name);
		else
		{
			printf("FAIL: %s\n", name);
			++g_failures;
		}
	}

	unsigned int MakeIp(const char *s)
	{
		unsigned int a = 0, b = 0, c = 0, d = 0;
		sscanf_s(s, "%u.%u.%u.%u", &a, &b, &c, &d);
		return (a << 24) | (b << 16) | (c << 8) | d;
	}

	struct Stats
	{
		double avg_us;
		double min_us;
		double p50_us;
		double p95_us;
		double p99_us;
		double max_us;
	};

	Stats Summarize(std::vector<double> &samples)
	{
		std::sort(samples.begin(), samples.end());
		Stats stats = { 0, 0, 0, 0, 0, 0 };

		if (samples.empty())
			return stats;

		double sum = 0;
		for (size_t i = 0; i < samples.size(); ++i)
			sum += samples[i];

		stats.avg_us = sum / samples.size();
		stats.min_us = samples.front();
		stats.max_us = samples.back();
		stats.p50_us = samples[(size_t)((samples.size() - 1) * 0.50)];
		stats.p95_us = samples[(size_t)((samples.size() - 1) * 0.95)];
		stats.p99_us = samples[(size_t)((samples.size() - 1) * 0.99)];
		return stats;
	}

	void PrintStats(const char *label, Stats stats)
	{
		printf("%-58s avg=%8.3f us  min=%8.3f  p50=%8.3f  p95=%8.3f  p99=%8.3f  max=%8.2f\n",
			label, stats.avg_us, stats.min_us, stats.p50_us, stats.p95_us, stats.p99_us, stats.max_us);
	}

	unsigned int GeneratePublicIp(unsigned int index)
	{
		// Deterministic pseudo-random public-looking IPv4 address.
		unsigned int x = (index + 1) * 2654435761u;
		x ^= x >> 16;
		x *= 0x7FEB352Du;
		x ^= x >> 15;
		x *= 0x846CA68Bu;
		x ^= x >> 16;
		return x;
	}

	// Mirrors the hot path of WSENetworkContext::GetLocalizedServerName plus the
	// caller's default-name copy: private-IP filter, critical section, DB lookup,
	// language mapping, name lookup and string assignment. Every call performs a
	// full database lookup.
	class ServerNameResolverPath
	{
	public:
		ServerNameResolverPath(WSEGeoIP &geo, const std::map<std::string, std::string> &names, const std::string &default_name)
			: m_geo(geo), m_names(names), m_default_name(default_name)
		{
			InitializeCriticalSectionAndSpinCount(&m_critical_section, 1000);
		}

		~ServerNameResolverPath()
		{
			DeleteCriticalSection(&m_critical_section);
		}

		bool Resolve(unsigned int ipv4_host_order, std::string &name)
		{
			name = m_default_name;

			if (WSEGeoIPIsPrivateIPv4(ipv4_host_order))
				return false;

			EnterCriticalSection(&m_critical_section);

			std::string language;
			std::string country;

			if (m_geo.LookupCountry(ipv4_host_order, country))
				language = WSEGeoIPLanguageForCountry(country);

			bool found = false;

			if (!language.empty())
			{
				std::map<std::string, std::string>::const_iterator it = m_names.find(language);

				if (it != m_names.end())
				{
					name = it->second;
					found = true;
				}
			}

			LeaveCriticalSection(&m_critical_section);
			return found;
		}

	private:
		WSEGeoIP &m_geo;
		const std::map<std::string, std::string> &m_names;
		const std::string &m_default_name;
		CRITICAL_SECTION m_critical_section;
	};
}

int main(int argc, char **argv)
{
	const char *db_path = argc > 1 ? argv[1] : "WSE2/ip.mmdb";

	printf("== Mapping tests\n");
	Check(WSEGeoIPLanguageForCountry("CN") == "cns", "CN -> cns");
	Check(WSEGeoIPLanguageForCountry("HK") == "cns", "HK -> cns");
	Check(WSEGeoIPLanguageForCountry("MO") == "cns", "MO -> cns");
	Check(WSEGeoIPLanguageForCountry("TW") == "cnt", "TW -> cnt");
	Check(WSEGeoIPLanguageForCountry("CZ") == "cz", "CZ -> cz");
	Check(WSEGeoIPLanguageForCountry("DE") == "de", "DE -> de");
	Check(WSEGeoIPLanguageForCountry("CH") == "de", "CH -> de");
	Check(WSEGeoIPLanguageForCountry("US") == "en", "US -> en");
	Check(WSEGeoIPLanguageForCountry("GB") == "en", "GB -> en");
	Check(WSEGeoIPLanguageForCountry("CA") == "en", "CA -> en");
	Check(WSEGeoIPLanguageForCountry("SG") == "en", "SG -> en");
	Check(WSEGeoIPLanguageForCountry("BE") == "", "BE -> default");
	Check(WSEGeoIPLanguageForCountry("LU") == "", "LU -> default");
	Check(WSEGeoIPLanguageForCountry("MX") == "es", "MX -> es");
	Check(WSEGeoIPLanguageForCountry("FR") == "fr", "FR -> fr");
	Check(WSEGeoIPLanguageForCountry("HU") == "hu", "HU -> hu");
	Check(WSEGeoIPLanguageForCountry("PL") == "pl", "PL -> pl");
	Check(WSEGeoIPLanguageForCountry("TR") == "tr", "TR -> tr");
	Check(WSEGeoIPLanguageForCountry("jp") == "", "lowercase JP -> default");
	Check(WSEGeoIPLanguageForCountry("JP") == "", "JP -> default");
	Check(WSEGeoIPNormalizeLanguage(" CNS ") == "cns", "language normalization");
	Check(WSEGeoIPIsSupportedLanguage("en"), "en supported");
	Check(WSEGeoIPIsSupportedLanguage("cns"), "cns supported");
	Check(!WSEGeoIPIsSupportedLanguage("ru"), "ru unsupported");
	Check(!WSEGeoIPIsSupportedLanguage("zh-Hans"), "zh-Hans unsupported (exact code only)");

	printf("== Truncation tests\n");
	bool truncated = false;
	std::string long_ascii(60, 'a');
	std::string truncated_name = WSEGeoIPTruncateServerName(long_ascii, 49, truncated);
	Check(truncated_name.size() == 49 && truncated, "ASCII truncate to 49 bytes");
	std::string chinese;
	for (int i = 0; i < 20; ++i)
		chinese += "\xE4\xB8\xAD";
	truncated = false;
	truncated_name = WSEGeoIPTruncateServerName(chinese, 49, truncated);
	Check(truncated_name.size() == 48 && truncated, "UTF-8 truncate stays on character boundary");
	truncated = false;
	Check(WSEGeoIPTruncateServerName("short", 49, truncated) == "short" && !truncated, "short name not truncated");

	printf("== Private address tests\n");
	Check(WSEGeoIPIsPrivateIPv4(MakeIp("10.0.0.1")), "10/8 private");
	Check(WSEGeoIPIsPrivateIPv4(MakeIp("172.16.0.1")), "172.16/12 private");
	Check(!WSEGeoIPIsPrivateIPv4(MakeIp("172.32.0.1")), "172.32.0.1 public");
	Check(WSEGeoIPIsPrivateIPv4(MakeIp("192.168.1.1")), "192.168/16 private");
	Check(WSEGeoIPIsPrivateIPv4(MakeIp("127.0.0.1")), "loopback private");
	Check(WSEGeoIPIsPrivateIPv4(MakeIp("100.64.0.1")), "100.64/10 private");
	Check(WSEGeoIPIsPrivateIPv4(MakeIp("224.0.0.1")), "multicast private");
	Check(!WSEGeoIPIsPrivateIPv4(MakeIp("8.8.8.8")), "8.8.8.8 public");


	printf("== Database tests (%s)\n", db_path);
	WSEGeoIP geo;
	std::string error;
	if (!geo.Load(db_path, error))
	{
		printf("FAIL: unable to load database: %s\n", error.c_str());
		return 2;
	}

	std::string country;
	Check(geo.LookupCountry(MakeIp("8.8.8.8"), country) && country == "US", "8.8.8.8 -> US");
	Check(geo.LookupCountry(MakeIp("114.114.114.114"), country) && country == "CN", "114.114.114.114 -> CN");
	Check(geo.LookupCountry(MakeIp("119.179.221.92"), country) && country == "CN", "119.179.221.92 -> CN");
	Check(geo.LookupCountry(MakeIp("168.95.1.1"), country) && country == "TW", "168.95.1.1 -> TW");
	Check(geo.LookupCountry(MakeIp("203.80.96.9"), country) && country == "HK", "203.80.96.9 -> HK");
	Check(geo.LookupCountry(MakeIp("91.198.174.192"), country) && country == "NL", "91.198.174.192 -> NL");
	Check(!geo.LookupCountry(MakeIp("192.168.1.1"), country), "192.168.1.1 -> no country");
	Check(!geo.LookupCountry(MakeIp("127.0.0.1"), country), "127.0.0.1 -> no country");

	printf("== Latency benchmark (timer overhead is included)\n");

	LARGE_INTEGER frequency;
	QueryPerformanceFrequency(&frequency);

	const size_t db_samples = 20000;
	std::vector<unsigned int> ips;
	std::unordered_set<unsigned int> seen;
	for (unsigned int i = 0; ips.size() < db_samples; ++i)
	{
		unsigned int ip = GeneratePublicIp(i);
		if (WSEGeoIPIsPrivateIPv4(ip) || !seen.insert(ip).second)
			continue;
		ips.push_back(ip);
	}

	std::map<std::string, std::string> names;
	const char *langs[] = { "cns", "cnt", "cz", "de", "en", "es", "fr", "hu", "pl", "tr" };
	for (size_t i = 0; i < sizeof(langs) / sizeof(langs[0]); ++i)
		names[langs[i]] = std::string("Server name ") + langs[i];

	std::string default_name = "Default server name";

	ServerNameResolverPath resolver(geo, names, default_name);
	std::string resolved_name;
	Check(resolver.Resolve(MakeIp("8.8.8.8"), resolved_name) && resolved_name == "Server name en", "full path: 8.8.8.8 -> en name");
	Check(resolver.Resolve(MakeIp("203.80.96.9"), resolved_name) && resolved_name == "Server name cns", "full path: 203.80.96.9 -> cns name");
	Check(!resolver.Resolve(MakeIp("192.168.1.1"), resolved_name) && resolved_name == default_name, "full path: private IP keeps default name");

	std::vector<double> lookup_samples;
	lookup_samples.reserve(db_samples);
	std::vector<double> full_samples;
	full_samples.reserve(db_samples);

	// Warm up both code paths and the MMDB pages so first-touch effects do not
	// bias either measured pass.
	for (size_t i = 0; i < ips.size(); ++i)
	{
		std::string warm_country;
		geo.LookupCountry(ips[i], warm_country);
		resolver.Resolve(ips[i], resolved_name);
	}

	for (size_t i = 0; i < ips.size(); ++i)
	{
		LARGE_INTEGER start, end;
		std::string found_country;
		QueryPerformanceCounter(&start);
		geo.LookupCountry(ips[i], found_country);
		QueryPerformanceCounter(&end);
		lookup_samples.push_back((double)(end.QuadPart - start.QuadPart) * 1000000.0 / (double)frequency.QuadPart);
	}

	for (size_t i = 0; i < ips.size(); ++i)
	{
		LARGE_INTEGER start, end;
		QueryPerformanceCounter(&start);
		resolver.Resolve(ips[i], resolved_name);
		QueryPerformanceCounter(&end);
		full_samples.push_back((double)(end.QuadPart - start.QuadPart) * 1000000.0 / (double)frequency.QuadPart);
	}

	Stats lookup_stats = Summarize(lookup_samples);
	Stats full_stats = Summarize(full_samples);
	PrintStats("DB lookup only", lookup_stats);
	PrintStats("Full path: DB + mapping + name lookup + copy", full_stats);

	const size_t baseline_iterations = 100000;
	std::vector<double> baseline_samples;
	baseline_samples.reserve(baseline_iterations);

	for (size_t i = 0; i < baseline_iterations; ++i)
	{
		LARGE_INTEGER start, end;
		QueryPerformanceCounter(&start);
		std::string baseline_name = default_name;
		QueryPerformanceCounter(&end);
		baseline_samples.push_back((double)(end.QuadPart - start.QuadPart) * 1000000.0 / (double)frequency.QuadPart);
	}

	Stats baseline_stats = Summarize(baseline_samples);
	PrintStats("Baseline: copy default server name", baseline_stats);

	if (g_failures)
	{
		printf("%d test(s) failed\n", g_failures);
		return 1;
	}

	printf("All tests passed\n");
	return 0;
}
