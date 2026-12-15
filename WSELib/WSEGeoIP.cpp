#include "WSEGeoIP.h"

#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <vector>

namespace
{
	struct GeoValue
	{
		enum Type
		{
			TYPE_NONE = 0,
			TYPE_STRING,
			TYPE_MAP,
			TYPE_ARRAY,
			TYPE_UINT,
			TYPE_BOOL,
		};

		Type type;
		std::string str;
		std::map<std::string, GeoValue> map;
		std::vector<GeoValue> array;
		unsigned __int64 num;

		GeoValue() : type(TYPE_NONE), num(0) {}
	};

	class GeoDecoder
	{
	public:
		GeoDecoder(const unsigned char *data, size_t size) : m_data(data), m_size(size) {}

		bool DecodeValue(size_t &pos, size_t pointer_base, GeoValue &out, int depth, size_t &budget) const
		{
			if (depth > 512 || budget == 0 || pos >= m_size)
				return false;

			--budget;

			unsigned char ctrl = m_data[pos++];
			unsigned int type = (ctrl >> 5) & 0x7;

			if (type == 0)
			{
				if (pos >= m_size)
					return false;

				type = (unsigned int)m_data[pos++] + 7;
			}

			if (type == 1)
			{
				unsigned int pointer_size = (ctrl >> 3) & 0x3;
				unsigned int value = ctrl & 0x7;

				if (pointer_size == 3)
				{
					if (pos + 4 > m_size)
						return false;

					value = ReadU32(m_data + pos);
					pos += 4;
				}
				else
				{
					unsigned int extra = pointer_size + 1;

					if (pos + extra > m_size)
						return false;

					for (unsigned int i = 0; i < extra; ++i)
						value = (value << 8) | m_data[pos++];

					if (pointer_size == 1)
						value += 2048;
					else if (pointer_size == 2)
						value += 526336;
				}

				if (value > m_size || pointer_base > m_size - value)
					return false;

				size_t target = pointer_base + value;

				if (target >= m_size)
					return false;

				return DecodeValue(target, pointer_base, out, depth + 1, budget);
			}

			unsigned int size = ctrl & 0x1F;

			if (size >= 29)
			{
				if (size == 29)
				{
					if (pos >= m_size)
						return false;

					size = 29 + m_data[pos++];
				}
				else if (size == 30)
				{
					if (pos + 2 > m_size)
						return false;

					size = 285 + ReadU16(m_data + pos);
					pos += 2;
				}
				else
				{
					if (pos + 3 > m_size)
						return false;

					size = 65821 + ReadU24(m_data + pos);
					pos += 3;
				}
			}

			switch (type)
			{
			case 2:
			case 4:
				{
					if (size > m_size - pos)
						return false;

					out.type = GeoValue::TYPE_STRING;
					out.str.assign((const char *)m_data + pos, size);
					pos += size;
					return true;
				}
			case 3:
			case 15:
				{
					if (size > m_size - pos)
						return false;

					pos += size;
					return true;
				}
			case 5:
			case 6:
			case 8:
			case 9:
			case 10:
				{
					if (size > m_size - pos)
						return false;

					if (size > 8)
					{
						pos += size;
					}
					else
					{
						unsigned __int64 value = 0;

						for (unsigned int i = 0; i < size; ++i)
							value = (value << 8) | m_data[pos++];

						out.num = value;
					}

					out.type = GeoValue::TYPE_UINT;
					return true;
				}
			case 7:
				{
					out.type = GeoValue::TYPE_MAP;

					for (unsigned int i = 0; i < size; ++i)
					{
						GeoValue key;

						if (!DecodeValue(pos, pointer_base, key, depth + 1, budget))
							return false;

						if (key.type != GeoValue::TYPE_STRING)
							return false;

						GeoValue value;

						if (!DecodeValue(pos, pointer_base, value, depth + 1, budget))
							return false;

						out.map[key.str] = value;
					}

					return true;
				}
			case 11:
				{
					out.type = GeoValue::TYPE_ARRAY;

					for (unsigned int i = 0; i < size; ++i)
					{
						GeoValue value;

						if (!DecodeValue(pos, pointer_base, value, depth + 1, budget))
							return false;

						out.array.push_back(value);
					}

					return true;
				}
			case 13:
				{
					out.type = GeoValue::TYPE_NONE;
					return true;
				}
			case 14:
				{
					out.type = GeoValue::TYPE_BOOL;
					out.num = size ? 1 : 0;
					return true;
				}
			default:
				return false;
			}
		}

	private:
		static unsigned int ReadU16(const unsigned char *p)
		{
			return ((unsigned int)p[0] << 8) | p[1];
		}

		static unsigned int ReadU24(const unsigned char *p)
		{
			return ((unsigned int)p[0] << 16) | ((unsigned int)p[1] << 8) | p[2];
		}

		static unsigned int ReadU32(const unsigned char *p)
		{
			return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) | ((unsigned int)p[2] << 8) | p[3];
		}

		const unsigned char *m_data;
		size_t m_size;
	};

	static bool ReadWholeFile(const std::string &path, std::vector<unsigned char> &out, std::string &error)
	{
		int wide_length = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), (int)path.size(), NULL, 0);

		if (wide_length <= 0)
		{
			error = "invalid UTF-8 path";
			return false;
		}

		std::vector<wchar_t> wide_path((size_t)wide_length + 1);
		MultiByteToWideChar(CP_UTF8, 0, path.c_str(), (int)path.size(), &wide_path[0], wide_length);
		wide_path[wide_length] = L'\0';

		HANDLE file = CreateFileW(&wide_path[0], GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

		if (file == INVALID_HANDLE_VALUE)
		{
			error = "unable to open file";
			return false;
		}

		LARGE_INTEGER file_size;

		if (!GetFileSizeEx(file, &file_size) || file_size.QuadPart <= 0 || file_size.QuadPart > (LONGLONG)0x7FFFFFFF)
		{
			CloseHandle(file);
			error = "invalid file size";
			return false;
		}

		out.resize((size_t)file_size.QuadPart);
		size_t total_read = 0;

		while (total_read < out.size())
		{
			DWORD to_read = (DWORD)((out.size() - total_read) > 0x40000000 ? 0x40000000 : (out.size() - total_read));
			DWORD num_read = 0;

			if (!ReadFile(file, &out[total_read], to_read, &num_read, NULL) || num_read == 0)
			{
				CloseHandle(file);
				out.clear();
				error = "unable to read file";
				return false;
			}

			total_read += num_read;
		}

		CloseHandle(file);
		return true;
	}

	static std::string Trim(const std::string &str)
	{
		size_t start = 0;
		size_t end = str.size();

		while (start < end && std::isspace((unsigned char)str[start]))
			++start;

		while (end > start && std::isspace((unsigned char)str[end - 1]))
			--end;

		return str.substr(start, end - start);
	}

	static const char *s_cns_countries[] = { "CN", "HK", "MO", NULL };
	static const char *s_cnt_countries[] = { "TW", NULL };
	static const char *s_cz_countries[] = { "CZ", NULL };
	static const char *s_de_countries[] = { "AT", "CH", "DE", "LI", NULL };
	static const char *s_en_countries[] = {
		"US", "GB", "CA", "AU", "NZ", "IE", "SG",
		"ZA", "NG", "GH", "KE", "UG", "TZ", "ZM", "ZW", "MW", "BW", "NA", "LS", "SZ", "LR", "SL", "GM", "SS",
		"BZ", "JM", "TT", "BS", "BB", "GY", "DM", "GD", "KN", "LC", "VC", "AG",
		"FJ", "PG", "SB", "WS", "TO", "TV", "KI", "MH", "NR", "PW", "FM", "VU",
		"AI", "AS", "BM", "CK", "GG", "GI", "GU", "IM", "JE", "KY", "MP", "MS", "NF", "NU", "PN", "SH", "TC", "TK", "VG", "VI", "IO",
		NULL
	};
	static const char *s_es_countries[] = {
		"ES", "MX", "AR", "BO", "CL", "CO", "CR", "CU", "DO", "EC", "SV", "GT", "HN", "NI", "PA", "PY", "PE", "PR", "UY", "VE", "GQ",
		NULL
	};
	static const char *s_fr_countries[] = {
		"FR", "MC", "SN", "CI", "ML", "BF", "NE", "GN", "TG", "BJ", "GA", "CG", "CD", "CM", "CF", "TD", "DJ", "MG", "KM", "HT",
		"NC", "PF", "WF", "GF", "GP", "MQ", "RE", "YT", "PM", "BL", "MF", "TF",
		NULL
	};
	static const char *s_hu_countries[] = { "HU", NULL };
	static const char *s_pl_countries[] = { "PL", NULL };
	static const char *s_tr_countries[] = { "TR", NULL };

	struct LanguageCountryList
	{
		const char *language;
		const char * const *countries;
	};

	static const LanguageCountryList s_language_countries[] =
	{
		{ "cns", s_cns_countries },
		{ "cnt", s_cnt_countries },
		{ "cz", s_cz_countries },
		{ "de", s_de_countries },
		{ "en", s_en_countries },
		{ "es", s_es_countries },
		{ "fr", s_fr_countries },
		{ "hu", s_hu_countries },
		{ "pl", s_pl_countries },
		{ "tr", s_tr_countries },
	};

	static std::string Uppercase(std::string str)
	{
		for (size_t i = 0; i < str.size(); ++i)
			str[i] = (char)std::toupper((unsigned char)str[i]);

		return str;
	}

	static bool ExtractIsoCode(const GeoValue &value, std::string &code)
	{
		if (value.type != GeoValue::TYPE_MAP)
			return false;

		std::map<std::string, GeoValue>::const_iterator it = value.map.find("country");

		if (it != value.map.end())
		{
			const GeoValue &country = it->second;

			if (country.type == GeoValue::TYPE_MAP)
			{
				std::map<std::string, GeoValue>::const_iterator iso = country.map.find("iso_code");

				if (iso != country.map.end() && iso->second.type == GeoValue::TYPE_STRING)
				{
					code = iso->second.str;
					return !code.empty();
				}
			}
		}

		it = value.map.find("registered_country");

		if (it != value.map.end())
		{
			const GeoValue &country = it->second;

			if (country.type == GeoValue::TYPE_MAP)
			{
				std::map<std::string, GeoValue>::const_iterator iso = country.map.find("iso_code");

				if (iso != country.map.end() && iso->second.type == GeoValue::TYPE_STRING)
				{
					code = iso->second.str;
					return !code.empty();
				}
			}
		}

		return false;
	}
}

struct WSEGeoIP::Impl
{
	std::vector<unsigned char> data;
	unsigned int node_count;
	unsigned int record_size;
	unsigned int ip_version;
	size_t tree_size;
	size_t data_section_start;
	bool loaded;

	Impl() : node_count(0), record_size(0), ip_version(0), tree_size(0), data_section_start(0), loaded(false) {}

	unsigned int ReadRecord(unsigned int node, unsigned int bit) const
	{
		if (record_size == 24)
		{
			const unsigned char *p = &data[(size_t)node * 6 + bit * 3];
			return ((unsigned int)p[0] << 16) | ((unsigned int)p[1] << 8) | p[2];
		}
		else if (record_size == 28)
		{
			const unsigned char *p = &data[(size_t)node * 7];
			unsigned int low = ((unsigned int)p[0] << 16) | ((unsigned int)p[1] << 8) | p[2];
			unsigned int high = ((unsigned int)p[4] << 16) | ((unsigned int)p[5] << 8) | p[6];

			if (bit == 0)
				return low | (((unsigned int)p[3] & 0xF0) << 20);

			return high | (((unsigned int)p[3] & 0x0F) << 24);
		}
		else
		{
			const unsigned char *p = &data[(size_t)node * 8 + bit * 4];
			return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) | ((unsigned int)p[2] << 8) | p[3];
		}
	}
};

WSEGeoIP::WSEGeoIP() : m_impl(new Impl()) {}

WSEGeoIP::~WSEGeoIP()
{
	delete m_impl;
}

void WSEGeoIP::Unload()
{
	m_impl->data.clear();
	m_impl->node_count = 0;
	m_impl->record_size = 0;
	m_impl->ip_version = 0;
	m_impl->tree_size = 0;
	m_impl->data_section_start = 0;
	m_impl->loaded = false;
}

bool WSEGeoIP::IsLoaded() const
{
	return m_impl->loaded;
}

bool WSEGeoIP::Load(const std::string &path, std::string &error)
{
	Unload();
	error.clear();

	std::vector<unsigned char> data;

	if (!ReadWholeFile(path, data, error))
		return false;

	static const unsigned char marker[] = { 0xAB, 0xCD, 0xEF, 'M', 'a', 'x', 'M', 'i', 'n', 'd', '.', 'c', 'o', 'm' };
	const size_t marker_size = sizeof(marker);

	if (data.size() < marker_size)
	{
		error = "file is too small to be an MMDB database";
		return false;
	}

	size_t search_start = data.size() > 128 * 1024 ? data.size() - 128 * 1024 : 0;
	size_t marker_pos = (size_t)-1;
	size_t i = data.size() - marker_size;

	while (true)
	{
		if (memcmp(&data[i], marker, marker_size) == 0)
		{
			marker_pos = i;
			break;
		}

		if (i == search_start)
			break;

		--i;
	}

	if (marker_pos == (size_t)-1)
	{
		error = "MMDB metadata marker not found";
		return false;
	}

	size_t metadata_start = marker_pos + marker_size;
	GeoDecoder decoder(&data[0], data.size());
	GeoValue metadata;
	size_t pos = metadata_start;
	size_t budget = 65536;

	if (!decoder.DecodeValue(pos, metadata_start, metadata, 0, budget) || metadata.type != GeoValue::TYPE_MAP)
	{
		error = "unable to decode MMDB metadata";
		return false;
	}

	std::map<std::string, GeoValue>::const_iterator it = metadata.map.find("node_count");
	std::map<std::string, GeoValue>::const_iterator it_record = metadata.map.find("record_size");
	std::map<std::string, GeoValue>::const_iterator it_ip = metadata.map.find("ip_version");

	if (it == metadata.map.end() || it_record == metadata.map.end() || it_ip == metadata.map.end())
	{
		error = "MMDB metadata is missing required fields";
		return false;
	}

	if (it->second.type != GeoValue::TYPE_UINT || it_record->second.type != GeoValue::TYPE_UINT || it_ip->second.type != GeoValue::TYPE_UINT)
	{
		error = "MMDB metadata has invalid field types";
		return false;
	}

	unsigned __int64 node_count = it->second.num;
	unsigned __int64 record_size = it_record->second.num;
	unsigned __int64 ip_version = it_ip->second.num;

	if ((record_size != 24 && record_size != 28 && record_size != 32) || (ip_version != 4 && ip_version != 6))
	{
		error = "unsupported MMDB record size or IP version";
		return false;
	}

	if (node_count == 0 || node_count > 0xFFFFFFFFULL)
	{
		error = "invalid MMDB node count";
		return false;
	}

	unsigned __int64 tree_size_64 = node_count * (record_size / 4);

	if (tree_size_64 > data.size() || tree_size_64 + 16 > marker_pos)
	{
		error = "MMDB search tree is out of bounds";
		return false;
	}

	m_impl->data.swap(data);
	m_impl->node_count = (unsigned int)node_count;
	m_impl->record_size = (unsigned int)record_size;
	m_impl->ip_version = (unsigned int)ip_version;
	m_impl->tree_size = (size_t)tree_size_64;
	m_impl->data_section_start = (size_t)tree_size_64 + 16;
	m_impl->loaded = true;
	return true;
}

bool WSEGeoIP::LookupCountry(unsigned int ipv4_host_order, std::string &country_code) const
{
	country_code.clear();

	if (!m_impl->loaded)
		return false;

	unsigned int node = 0;
	unsigned int total_bits = m_impl->ip_version == 6 ? 128 : 32;
	unsigned int record = 0;

	for (unsigned int i = 0; i < total_bits; ++i)
	{
		unsigned int bit = 0;

		if (m_impl->ip_version == 6)
		{
			if (i >= 96)
				bit = (ipv4_host_order >> (127 - i)) & 1;
		}
		else
		{
			bit = (ipv4_host_order >> (31 - i)) & 1;
		}

		record = m_impl->ReadRecord(node, bit);

		if (record < m_impl->node_count)
		{
			node = record;
			continue;
		}

		if (record == m_impl->node_count)
			return false;

		size_t delta = (size_t)record - m_impl->node_count;

		if (delta < 16)
			return false;

		size_t data_offset = m_impl->tree_size + delta;

		if (data_offset >= m_impl->data.size() || m_impl->data_section_start > m_impl->data.size())
			return false;

		GeoDecoder decoder(&m_impl->data[0], m_impl->data.size());
		GeoValue value;
		size_t pos = data_offset;
		size_t budget = 65536;

		if (!decoder.DecodeValue(pos, m_impl->data_section_start, value, 0, budget))
			return false;

		std::string code;

		if (!ExtractIsoCode(value, code))
			return false;

		country_code = Uppercase(Trim(code));
		return !country_code.empty();
	}

	(void)record;
	return false;
}

bool WSEGeoIPIsPrivateIPv4(unsigned int ip)
{
	unsigned int a = (ip >> 24) & 0xFF;
	unsigned int b = (ip >> 16) & 0xFF;
	unsigned int c = (ip >> 8) & 0xFF;

	if (a == 0 || a == 10 || a == 127 || a >= 224)
		return true;

	if (a == 100 && b >= 64 && b <= 127)
		return true;

	if (a == 169 && b == 254)
		return true;

	if (a == 172 && b >= 16 && b <= 31)
		return true;

	if (a == 192 && b == 168)
		return true;

	if (a == 192 && b == 0 && (c == 0 || c == 2))
		return true;

	if (a == 198 && (b == 18 || b == 19))
		return true;

	if (a == 198 && b == 51 && c == 100)
		return true;

	if (a == 203 && b == 0 && c == 113)
		return true;

	return false;
}

std::string WSEGeoIPNormalizeLanguage(const std::string &language)
{
	std::string result = Trim(language);

	for (size_t i = 0; i < result.size(); ++i)
	{
		char c = result[i];

		if (c == '_')
			c = '-';

		result[i] = (char)std::tolower((unsigned char)c);
	}

	return result;
}

bool WSEGeoIPIsSupportedLanguage(const std::string &language)
{
	static const char *supported[] = { "cns", "cnt", "cz", "de", "en", "es", "fr", "hu", "pl", "tr" };
	std::string normalized = WSEGeoIPNormalizeLanguage(language);

	for (size_t i = 0; i < sizeof(supported) / sizeof(supported[0]); ++i)
	{
		if (normalized == supported[i])
			return true;
	}

	return false;
}

std::string WSEGeoIPLanguageForCountry(const std::string &country_code)
{
	std::string country = Uppercase(Trim(country_code));

	if (country.empty())
		return "";

	for (size_t i = 0; i < sizeof(s_language_countries) / sizeof(s_language_countries[0]); ++i)
	{
		for (const char * const *it = s_language_countries[i].countries; *it; ++it)
		{
			if (country == *it)
				return s_language_countries[i].language;
		}
	}

	return "";
}

std::string WSEGeoIPTruncateServerName(const std::string &name, size_t max_bytes, bool &truncated)
{
	truncated = false;

	if (name.size() <= max_bytes)
		return name;

	size_t pos = 0;

	while (pos < name.size())
	{
		unsigned char c = (unsigned char)name[pos];
		size_t len = 1;

		if ((c & 0x80) == 0)
			len = 1;
		else if ((c & 0xE0) == 0xC0)
			len = 2;
		else if ((c & 0xF0) == 0xE0)
			len = 3;
		else if ((c & 0xF8) == 0xF0)
			len = 4;

		if (len > 1)
		{
			if (pos + len > name.size())
			{
				len = 1;
			}
			else
			{
				bool valid = true;

				for (size_t j = 1; j < len; ++j)
				{
					if (((unsigned char)name[pos + j] & 0xC0) != 0x80)
					{
						valid = false;
						break;
					}
				}

				if (!valid)
					len = 1;
			}
		}

		if (pos + len > max_bytes)
			break;

		pos += len;
	}

	truncated = true;
	return name.substr(0, pos);
}
