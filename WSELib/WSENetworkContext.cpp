#include "WSENetworkContext.h"

#include <cctype>
#include <cstring>
#include <stdint.h>
#include <winhttp.h>
#include "fmod.h"
#include "WSE.h"

namespace
{
	// Windows 7 and 8.0: WinHTTP offers no TLS 1.2 unless asked to (7 SP1 also
	// needs KB3140245). 8.1 and later already do, and are left to their own
	// defaults. RtlGetVersion, as GetVersionEx lies to an unmanifested exe.
	bool NeedsExplicitTls12()
	{
		static int needs = -1; // the same answer from any thread, so no lock

		if (needs < 0)
		{
			typedef LONG (WINAPI *RtlGetVersionFunc)(OSVERSIONINFOEXW *);
			OSVERSIONINFOEXW version_info;

			ZeroMemory(&version_info, sizeof(version_info));
			version_info.dwOSVersionInfoSize = sizeof(version_info);

			RtlGetVersionFunc rtl_get_version = (RtlGetVersionFunc)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion");

			if (rtl_get_version && rtl_get_version(&version_info) == 0)
				needs = (version_info.dwMajorVersion < 6 || (version_info.dwMajorVersion == 6 && version_info.dwMinorVersion < 3)) ? 1 : 0;
			else
				needs = 0;
		}

		return needs == 1;
	}

	struct HttpTarget
	{
		rgl::string host;
		rgl::string path;
		INTERNET_PORT port;
		bool https_scheme;
	};

	// Vanilla's split, unchanged: the host follows the first "//" and ends at
	// the next '/', the path is everything after that '/' (WinHTTP puts the
	// leading '/' back and escapes the rest). On top of it: an "https:" scheme
	// and a ":port" at the end of the host. Vanilla passed "host:8080" whole
	// as the host name, which WinHTTP rejects, so no working URL changes.
	void ParseHttpUrl(const rgl::string &url, HttpTarget &target)
	{
		int hostIndex = url.index_of("//");
		rgl::string scheme;

		if (hostIndex >= 0)
		{
			scheme = url.substr(0, hostIndex).trimmed();
			scheme.lower();
			hostIndex += 2;
		}
		else
		{
			hostIndex = 0;
		}

		int hostEndIndex;
		int pathIndex = url.index_of('/', hostIndex);

		if (pathIndex >= 0)
		{
			hostEndIndex = pathIndex;
			pathIndex += 1;
		}
		else
		{
			pathIndex = url.length();
			hostEndIndex = pathIndex;
		}

		target.host = url.substr(hostIndex, hostEndIndex);
		target.path = url.substr(pathIndex, url.length());
		target.port = INTERNET_DEFAULT_PORT;
		target.https_scheme = scheme == "https:";

		int colonIndex = -1;

		if (target.host.length() > 0 && target.host[0] == '[')
		{
			int closeIndex = target.host.index_of(']');

			if (closeIndex >= 0 && closeIndex + 1 < target.host.length() && target.host[closeIndex + 1] == ':')
				colonIndex = closeIndex + 1;
		}
		else
		{
			colonIndex = target.host.index_of(':');

			if (colonIndex >= 0 && target.host.index_of(':', colonIndex + 1) >= 0) // bare IPv6 address, not a port
				colonIndex = -1;
		}

		if (colonIndex < 0)
			return;

		int numDigits = target.host.length() - colonIndex - 1;

		if (numDigits < 1 || numDigits > 5)
			return;

		int port = 0;

		for (int i = colonIndex + 1; i < target.host.length(); ++i)
		{
			if (target.host[i] < '0' || target.host[i] > '9')
				return;

			port = port * 10 + (target.host[i] - '0');
		}

		if (port < 1 || port > 65535)
			return;

		target.port = (INTERNET_PORT)port;
		target.host = target.host.substr(0, colonIndex);
	}

	// Errors that mean the TLS connection itself could not be made, before the
	// server saw any request.
	bool IsHttpsConnectError(DWORD error)
	{
		switch (error)
		{
		case ERROR_WINHTTP_CANNOT_CONNECT:
		case ERROR_WINHTTP_CONNECTION_ERROR:
		case ERROR_WINHTTP_SECURE_FAILURE:
		case ERROR_WINHTTP_TIMEOUT:
			return true;
		}

		return false;
	}

	// Returns true on failure, like the operations' callers expect. A null
	// post_data sends a GET.
	bool SendHttpRequest(const HttpTarget &target, bool secure, rgl::string &response, rgl::string &user_agent, int timeout, rgl::string *post_data, bool &request_sent, DWORD &last_error)
	{
		bool error = true;
		wchar_t *host = target.host.to_utf8();
		wchar_t *path = target.path.to_utf8();
		wchar_t *userAgent = user_agent.to_utf8();
		HINTERNET session = NULL;
		HINTERNET connect = NULL;
		HINTERNET request = NULL;

		request_sent = false;
		last_error = 0;
		session = WinHttpOpen(userAgent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0); // vanilla: honours the WinHTTP proxy (netsh winhttp)

		if (session && secure && NeedsExplicitTls12())
		{
			DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;

			WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols)); // refused without KB3140245: the default stays
		}

		if (session)
			connect = WinHttpConnect(session, host, target.port, 0);

		if (connect)
			request = WinHttpOpenRequest(connect, post_data ? L"POST" : NULL, path, NULL, WINHTTP_NO_REFERER, NULL, secure ? WINHTTP_FLAG_SECURE : 0);

		if (request)
		{
			WinHttpSetTimeouts(request, timeout, timeout, timeout, timeout);

			if (secure)
			{
				// As vanilla's own HTTPS requests: certificate errors are ignored.
				DWORD securityFlags = SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_UNKNOWN_CA;

				WinHttpSetOption(request, WINHTTP_OPTION_SECURITY_FLAGS, &securityFlags, sizeof(securityFlags));
				WinHttpSetOption(request, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, WINHTTP_NO_CLIENT_CERT_CONTEXT, 0);
			}

			BOOL sent;

			if (post_data)
			{
				LPCWSTR additionalHeaders = L"Content-Type: application/x-www-form-urlencoded\r\n";
				DWORD headersLength = -1;
				LPSTR data = const_cast<char *>(post_data->c_str());
				DWORD data_len = strlen(data);

				sent = WinHttpSendRequest(request, additionalHeaders, headersLength, (LPVOID)data, data_len, data_len, NULL);
			}
			else
			{
				sent = WinHttpSendRequest(request, NULL, 0, NULL, 0, 0, NULL);
			}

			if (!sent)
				last_error = GetLastError();

			request_sent = sent != FALSE;

			if (sent && WinHttpReceiveResponse(request, NULL))
			{
				// As WSE2: the reply counts only once it has been read to the end.
				// A failed query or read ends the request as failed, instead of
				// handing on a cut-off reply (or, for a failed query, retrying it
				// forever with the last byte count, as the old loop did).
				while (true)
				{
					DWORD numBytesAvailable = 0;

					if (!WinHttpQueryDataAvailable(request, &numBytesAvailable))
						break;

					if (numBytesAvailable == 0)
					{
						error = false;
						break;
					}

					rgl::string dataRead;
					DWORD numBytesRead = 0;

					if (!WinHttpReadData(request, dataRead.get_buffer(numBytesAvailable), numBytesAvailable, &numBytesRead))
					{
						dataRead.release_buffer(0);
						break;
					}

					dataRead.release_buffer(numBytesRead);
					response += dataRead;
				}
			}

			WinHttpCloseHandle(request);
		}

		if (connect) WinHttpCloseHandle(connect);
		if (session) WinHttpCloseHandle(session);
		rgl::_delete_vec(userAgent);
		rgl::_delete_vec(path);
		rgl::_delete_vec(host);
		return error;
	}

	bool HttpRequest(const rgl::string &url, rgl::string &response, rgl::string &given_user_agent, int timeout, rgl::string *post_data)
	{
		HttpTarget target;

		ParseHttpUrl(url, target);

		// As WSE2: an empty user agent gets the game's own.
		rgl::string default_user_agent = "Mount Blade HTTP";
		rgl::string &user_agent = given_user_agent.length() > 0 ? given_user_agent : default_user_agent;
		bool request_sent = false;
		DWORD last_error = 0;
		bool error = SendHttpRequest(target, target.https_scheme, response, user_agent, timeout, post_data, request_sent, last_error);

		// Before this, "https://" was ignored and the request went out as plain
		// HTTP on port 80, and modules were written against that. If the TLS
		// connection can't be made, do the same, unless the URL named a port.
		if (error && !request_sent && target.https_scheme && target.port == INTERNET_DEFAULT_PORT && IsHttpsConnectError(last_error))
			error = SendHttpRequest(target, false, response, user_agent, timeout, post_data, request_sent, last_error);

		return error;
	}
}

bool WSENetworkContext::http_request(const rgl::string &url, rgl::string &response, rgl::string &user_agent, int timeout)
{
	return HttpRequest(url, response, user_agent, timeout, nullptr);
}

bool WSENetworkContext::http_post_request(const rgl::string &url, rgl::string &response, rgl::string &user_agent, int timeout, rgl::string &post_data)
{
	return HttpRequest(url, response, user_agent, timeout, &post_data);
}

DWORD WINAPI HTTPRequestThread(LPVOID param)
{
	HTTPConnection *conn = (HTTPConnection *)param;
	
	if (conn->m_post)
	{
		conn->m_failed = WSE->Network.http_post_request(conn->m_url, conn->m_response, conn->m_user_agent, conn->m_timeout * 1000, conn->m_post_data);
	}
	else
	{
		conn->m_failed = WSE->Network.http_request(conn->m_url, conn->m_response, conn->m_user_agent, conn->m_timeout * 1000);
	}

	// As vanilla and WSE2: the reply of a failed send_message_to_url is the
	// text "ERROR", handed to game_receive_url_response like any other reply.
	if (conn->m_failed && conn->m_vanilla_reply)
	{
		conn->m_response = "ERROR";
		conn->m_failed = false;
	}

	EnterCriticalSection(&WSE->Network.m_http_critical_section);
	WSE->Network.m_http_connections.push_back(conn);
	LeaveCriticalSection(&WSE->Network.m_http_critical_section);
	return EXIT_SUCCESS;
}

void StartHTTPRequest(HTTPConnection *conn)
{
	HANDLE hThread = CreateThread(NULL, 0, HTTPRequestThread, conn, 0, NULL);

	if (hThread)
	{
		CloseHandle(hThread);
		return;
	}

	// As WSE2: no thread, so the request failed; the failure callback still runs.
	conn->m_failed = true;
	EnterCriticalSection(&WSE->Network.m_http_critical_section);
	WSE->Network.m_http_connections.push_back(conn);
	LeaveCriticalSection(&WSE->Network.m_http_critical_section);
}

static bool StartsWithCaseInsensitive(const std::string &str, const char *prefix)
{
	size_t prefix_length = strlen(prefix);

	if (str.size() < prefix_length)
		return false;

	for (size_t i = 0; i < prefix_length; ++i)
	{
		if (tolower((unsigned char)str[i]) != tolower((unsigned char)prefix[i]))
			return false;
	}

	return true;
}

WSENetworkContext::WSENetworkContext()
{
	m_cur_nbuf = nullptr;
	m_ogp_server = nullptr;
#if defined WARBAND_DEDICATED
	m_rcon_server = nullptr;
	m_server_name_localization_loaded = false;
	m_server_name_localization_udp_enabled = false;
	m_server_name_localization_http_enabled = false;
	m_geo_log_enabled = false;
	InitializeCriticalSectionAndSpinCount(&m_localized_server_name_critical_section, 1000);
#endif
	m_remote_scripting = false;
	InitializeCriticalSectionAndSpinCount(&m_http_critical_section, 1000);
}

#if defined WARBAND_DEDICATED
void WSENetworkContext::LoadServerNameLocalization()
{
	EnterCriticalSection(&m_localized_server_name_critical_section);

	if (m_server_name_localization_loaded)
	{
		LeaveCriticalSection(&m_localized_server_name_critical_section);
		return;
	}

	m_server_name_localization_loaded = true;

	bool udp_enabled = WSE->SettingsIni.Bool("geoip", "bGeoServerNameUdp", true);
	bool http_enabled = WSE->SettingsIni.Bool("geoip", "bGeoServerNameHttp", true);
	m_geo_log_enabled = WSE->SettingsIni.Bool("geoip", "bGeoLog", true);

	if (!udp_enabled && !http_enabled)
	{
		WSE->Log.Info("Server name localization disabled: bGeoServerNameUdp and bGeoServerNameHttp are both 0");
		LeaveCriticalSection(&m_localized_server_name_critical_section);
		return;
	}

	std::string path = WSE->GetPath() + "WSE2\\ip.mmdb";
	std::string error;
	if (!m_geoip.Load(path, error))
	{
		WSE->Log.Warning("Server name localization disabled: failed to load GeoIP database '%s': %s", path.c_str(), error.c_str());
		LeaveCriticalSection(&m_localized_server_name_critical_section);
		return;
	}
	m_server_name_localization_udp_enabled = udp_enabled;
	m_server_name_localization_http_enabled = http_enabled;
	WSE->Log.Info("Server name localization enabled (UDP: %s, HTTP: %s, GeoIP database: %s)", udp_enabled ? "on" : "off", http_enabled ? "on" : "off", path.c_str());
	LeaveCriticalSection(&m_localized_server_name_critical_section);
}

bool WSENetworkContext::HandleSetLocalizedServerNameCommand(const rgl::string &command_line, std::string &result)
{
	std::string line(command_line.c_str(), command_line.length());

	if (!StartsWithCaseInsensitive(line, "set_server_name_"))
		return false;

	const size_t prefix_length = strlen("set_server_name_");
	size_t pos = prefix_length;
	size_t language_start = pos;

	while (pos < line.size() && !isspace((unsigned char)line[pos]))
		++pos;

	std::string language_token = line.substr(language_start, pos - language_start);

	if (language_token.empty())
	{
		result = "Input is not correct for the command. Use set_server_name_<language> <name>.";
		return true;
	}

	while (pos < line.size() && isspace((unsigned char)line[pos]))
		++pos;

	std::string server_name = line.substr(pos);

	while (!server_name.empty() && isspace((unsigned char)server_name[server_name.size() - 1]))
		server_name.erase(server_name.size() - 1);

	if (server_name.empty())
	{
		WSE->Log.Warning("Server name localization: empty server name for language '%s' ignored", language_token.c_str());
		result = "Server name cannot be empty.";
		return true;
	}

	std::string language = WSEGeoIPNormalizeLanguage(language_token);
	bool supported = WSEGeoIPIsSupportedLanguage(language);
	bool truncated = false;
	std::string stored_name = WSEGeoIPTruncateServerName(server_name, 49, truncated);

	if (truncated)
		WSE->Log.Warning("Server name localization: name for language '%s' exceeds 49 bytes and was truncated", language.c_str());

	if (!supported)
		WSE->Log.Warning("Server name localization: unknown language code '%s'", language.c_str());

	EnterCriticalSection(&m_localized_server_name_critical_section);
	m_localized_server_names[language] = stored_name;
	LeaveCriticalSection(&m_localized_server_name_critical_section);

	result = "Server name for language '" + language + "' is set.";

	if (truncated)
		result += " (truncated to 49 bytes)";

	if (!supported)
		result += " Warning: unknown language code.";

	return true;
}

bool WSENetworkContext::GetLocalizedServerName(unsigned int ipv4_host_order, bool http, std::string &name)
{
	if (!m_server_name_localization_loaded)
		LoadServerNameLocalization();

	if (WSEGeoIPIsPrivateIPv4(ipv4_host_order))
		return false;

	EnterCriticalSection(&m_localized_server_name_critical_section);

	bool enabled = http ? m_server_name_localization_http_enabled : m_server_name_localization_udp_enabled;

	if (!enabled)
	{
		LeaveCriticalSection(&m_localized_server_name_critical_section);
		return false;
	}

	std::string language;
	std::string country;

	if (m_geoip.LookupCountry(ipv4_host_order, country))
		language = WSEGeoIPLanguageForCountry(country);

	bool found = false;

	if (!language.empty())
	{
		std::map<std::string, std::string>::const_iterator it = m_localized_server_names.find(language);

		if (it != m_localized_server_names.end())
		{
			name = it->second;
			found = true;
		}
	}

	LeaveCriticalSection(&m_localized_server_name_critical_section);
	return found;
}
#endif

void WSENetworkContext::OnLoad()
{
	WSE->Hooks.HookFunction(this, wb::addresses::network_server_ReceiveMessage_entry, ServerNetworkMessageReceivedHook);
#if defined WARBAND
	WSE->Hooks.HookFunction(this, wb::addresses::network_client_ReceiveMessage_entry, ClientNetworkMessageReceivedHook);
#endif
	
	if (WSE->SettingsIni.Bool("ogp_server", "enabled", false))
	{
		m_ogp_server = new WSEOGPServer((unsigned short)WSE->SettingsIni.Int("ogp_server", "port", 22222));
	}
#if defined WARBAND_DEDICATED
	if (WSE->SettingsIni.Bool("rcon_server", "enabled", false))
	{
		m_rcon_server = new WSERCONServer((unsigned short)WSE->SettingsIni.Int("rcon_server", "port", 22222), WSE->SettingsIni.String("rcon_server", "password", ""));
	}
#endif

	WSE->Hooks.HookFunction(this, wb::addresses::CreateMbnetHost_entry, CreateMbnetHostHook);
	WSE->Hooks.HookFunction(this, wb::addresses::DestroyMbnetHost_entry, DestroyMbnetHostHook);
	WSE->Hooks.HookFunction(this, wb::addresses::CheckUrlReplies_entry, CheckUrlRepliesHook);
	WSE->Hooks.HookFunction(this, wb::addresses::XmlGetServerInfo, XmlGetServerInfoHook);
}

void WSENetworkContext::OnUnload()
{
	delete m_ogp_server;
	m_ogp_server = nullptr;
#if defined WARBAND_DEDICATED
	delete m_rcon_server;
	m_rcon_server = nullptr;
	EnterCriticalSection(&m_localized_server_name_critical_section);
	m_localized_server_names.clear();
	LeaveCriticalSection(&m_localized_server_name_critical_section);
	m_geoip.Unload();
	DeleteCriticalSection(&m_localized_server_name_critical_section);
#endif
}

void WSENetworkContext::OnEvent(WSEContext *sender, WSEEvent evt, void *data)
{
	switch (evt)
	{
	case ModuleLoad:
		/*
		if ((warband->basic_game.website.length() ^ warband->basic_game.domain.length()) != 56) // INFO: using cracked master server
		{
			WSE->Hooks.UnhookFunction(this, wb::addresses::network_server_ReceiveMessage_entry);
			WSE->Hooks.UnhookFunction(this, wb::addresses::network_client_ReceiveMessage_entry);
			WSE->Hooks.HookFunction(this, wb::addresses::network_server_ReceiveMessage_entry, ClientNetworkMessageReceivedHook);
			WSE->Hooks.HookFunction(this, wb::addresses::network_client_ReceiveMessage_entry, ServerNetworkMessageReceivedHook);
		}
		*/
		warband->network_manager.anti_cheat = 0;
		m_horse_ff = false;
		m_show_xhair = true;
		m_compatible_multiplayer_version_no = WSE->ModuleSettingsIni.Int("", "compatible_multiplayer_version_no", 1157);
		m_break_compat = !WSE->ModuleSettingsIni.Bool("", "network_compatible", true);
		m_filter_mods = WSE->ModuleSettingsIni.Bool("", "hide_other_mod_servers", false);
		m_remote_scripting = WSE->SettingsIni.Bool("remote_debugging", "enabled", false);
		WSE->Hooks.HookFunctionConditional(this, m_break_compat, wb::addresses::network_manager_PopulatePlayerInfoServerEvent_entry, NetworkManagerPopulatePlayerInfoServerEventHook);
		WSE->Hooks.HookFunctionConditional(this, m_break_compat, wb::addresses::network_manager_PopulateServerOptionsServerEvent_entry, NetworkManagerPopulateServerOptionsServerEventHook);
		WSE->Hooks.HookFunctionConditional(this, m_break_compat, wb::addresses::network_server_ReceiveMessageServerJoinRequest_entry, ServerNetworkMessageReceivedServerJoinRequestHook);
#if defined WARBAND
		WSE->Hooks.HookFunctionConditional(this, m_break_compat, wb::addresses::network_manager_PopulatePlayerInfoClientEvent_entry, NetworkManagerPopulatePlayerInfoClientEventHook);
#endif
		if (m_break_compat)
			WSE->Hooks.HookMemory(this, wb::addresses::network_manager_GoldNumBits_entry, 30, 4);

#if defined WARBAND_DEDICATED
		LoadServerNameLocalization();
#endif
		break;
	case GameLoad:
		m_num_bits_skin = MbnetGetSizeInBits(warband->face_generator.num_skins);
		break;
	}
}

bool WSENetworkContext::IsNetworkCompatible() const
{
	return !m_break_compat;
}

void WSENetworkContext::ReceiveMultiplayerMessage(wb::network_buffer *nbuf, int player_no, int seq, int cur_seq)
{
	m_cur_nbuf = nbuf;
	
	int cursor = nbuf->cursor_in_bits - 4;
	unsigned short my_size = nbuf->extract_uint16(MM_SIZE_BITS);
			
	if (seq > cur_seq)
		WSE->Game.ExecuteScript(WSE_SCRIPT_MULTIPLAYER_MESSAGE_RECEIVED, 2, player_no, nbuf->extract_uint16(MM_MESSAGE_BITS));

	int cursor_diff = nbuf->cursor_in_bits - cursor;
			
	if (cursor_diff != my_size)
		nbuf->cursor_in_bits += my_size - cursor_diff;

	m_cur_nbuf = nullptr;
}

void WSENetworkContext::PopulateServerOptionsServerEvent(wb::multiplayer_event *evt)
{
	wb::network_buffer nbuf;
	
	if (m_break_compat)
		nbuf.pack_uint32(0, 1);

	nbuf.pack_uint32(warband->network_manager.control_block_dir, 1);
	nbuf.pack_uint32(warband->network_manager.ghost_mode, 2);
	nbuf.pack_uint32(warband->network_manager.combat_speed, 3);

	if (m_break_compat)
	{
		nbuf.pack_uint32(m_horse_ff, 1);
		nbuf.pack_uint32(m_show_xhair, 1);
	}

	evt->type = wb::mce_server_options;
	evt->add_buffer(nbuf);
}

bool WSENetworkContext::GetHorseFriendlyFire() const
{
	return m_horse_ff;
}

void WSENetworkContext::SetHorseFriendlyFire(bool value)
{
	if (!warband->basic_game.is_server())
		return;

	if (m_horse_ff != value)
	{
		m_horse_ff = value;
		BroadcastServerOptions();
	}
}

bool WSENetworkContext::GetShowCrosshair() const
{
	return m_show_xhair;
}

void WSENetworkContext::SetShowCrosshair(bool value)
{
	if (!warband->basic_game.is_server())
		return;

	if (m_show_xhair != value)
	{
		m_show_xhair = value;
		BroadcastServerOptions();
	}
}

void WSENetworkContext::BroadcastServerOptions()
{
	if (!warband->basic_game.is_server())
		return;
	
	wb::multiplayer_event evt;

	PopulateServerOptionsServerEvent(&evt);

	for (int i = 1; i < NUM_NETWORK_PLAYERS; ++i)
	{
		warband->multiplayer_data.players[i].send_event(evt);
	}
}

void WSENetworkContext::SendRemoteScript(wb::script *script, int num_params, int *params)
{
	wb::network_buffer nbuf;

	nbuf.pack_uint16(RemoteScriptMessage, MM_EVENT_BITS);
	nbuf.pack_int32(num_params, 5);

	for (int i = 0; i < num_params; ++i)
	{
		nbuf.pack_int32(params[i], 32);
	}

	nbuf.pack_int32(script->operations.num_operations, 12);

	for (int i = 0; i < script->operations.num_operations; ++i)
	{
		nbuf.pack_uint32(script->operations.operations[i].opcode, 12);
		nbuf.pack_uint32(script->operations.operations[i].opcode >> 30, 2);
		nbuf.pack_int32(script->operations.operations[i].num_operands, 5);

		for (int j = 0; j < script->operations.operations[i].num_operands; ++j)
		{
			nbuf.pack_uint64(script->operations.operations[i].operands[j], 32);

			if (script->operations.operations[i].operands[j] < 0)
			{
				nbuf.pack_int32(1, 1);
			}
			else
			{
				nbuf.pack_int32(0, 1);
				nbuf.pack_uint64(script->operations.operations[i].operands[j] >> 56, 7);
			}
		}
	}
	
	wb::multiplayer_event evt;

	evt.type = wb::mse_wse_event;
	evt.add_buffer(nbuf);
	warband->multiplayer_data.players[0].send_event(evt);
}

void WSENetworkContext::ReceiveRemoteScript(wb::network_buffer *nbuf, int player_no, int seq, int cur_seq)
{
	wb::operation_manager mgr;
	__int64 params[16];
	int num_params = nbuf->extract_int32(5);
	if (num_params > 16) num_params = 16;

	for (int i = 0; i < num_params; ++i)
	{
		params[i] = nbuf->extract_int32(32);
	}

	mgr.num_operations = nbuf->extract_int32(12);
	mgr.operations = rgl::_new<wb::operation>(mgr.num_operations);

	for (int i = 0; i < mgr.num_operations; ++i)
	{
		mgr.operations[i].opcode = nbuf->extract_uint32(12);
		mgr.operations[i].opcode |= nbuf->extract_uint32(2) << 30;
		mgr.operations[i].num_operands = nbuf->extract_int32(5);
		if (mgr.operations[i].num_operands > 16) mgr.operations[i].num_operands = 16;

		for (int j = 0; j < mgr.operations[i].num_operands; ++j)
		{
			mgr.operations[i].operands[j] = nbuf->extract_uint64(32);

			if (nbuf->extract_int32(1))
				mgr.operations[i].operands[j] |= (unsigned __int64)0xFFFFFFFF << 32;
			else
				mgr.operations[i].operands[j] |= nbuf->extract_uint64(7) << 56;
		}
	}
			
	if (m_remote_scripting && WSE->SettingsIni.Bool("remote_debugging", itostr(warband->multiplayer_data.players[player_no].get_unique_id()), false) && seq > cur_seq)
	{
		mgr.execute(0, 0, num_params, params);
	}
}

// send_message_to_url only.
// Vanilla's test for a reply part (sub_452FE0): empty is 0, a '-' at the start
// only sets the sign, CR and LF are skipped anywhere, any other non-digit
// (spaces and '+' included) makes it a string. No overflow check: it wraps.
static bool ParseVanillaReplyInteger(const rgl::string &part, int &value)
{
	const char *text = part.c_str();
	unsigned int magnitude = 0;
	bool negative = false;

	for (int i = 0; i < part.length(); ++i)
	{
		char c = text[i];

		if (i == 0 && c == '-')
			negative = true;
		else if (c >= '0' && c <= '9')
			magnitude = magnitude * 10 + (c - '0');
		else if (c != '\r' && c != '\n')
			return false;
	}

	value = (int)(negative ? 0u - magnitude : magnitude);
	return true;
}

// The advanced operations, as WSE2: empty is 0; otherwise, with the ends
// trimmed, an optional '-' followed by at least one digit and nothing else.
// A lone "-" or a part of spaces is a string.
static bool ParseAdvancedReplyInteger(const rgl::string &part, int &value)
{
	if (part.length() == 0)
	{
		value = 0;
		return true;
	}

	rgl::string trimmed = part.trimmed();
	int start = (trimmed.length() > 0 && trimmed[0] == '-') ? 1 : 0;

	if (trimmed.length() <= start)
		return false;

	for (int i = start; i < trimmed.length(); ++i)
	{
		if (!isdigit((unsigned char)trimmed[i]))
			return false;
	}

	value = strtol(part.c_str(), NULL, 10);
	return true;
}

void WSENetworkContext::HandleHTTPReplies()
{
	EnterCriticalSection(&m_http_critical_section);
	while (!m_http_connections.empty())
	{
		HTTPConnection *conn = m_http_connections.front();
		__int64 params[16];
		int num_params = 0;

		if (conn->m_failed)
		{
			if (conn->m_failure_script_no >= 0 && conn->m_failure_script_no < warband->script_manager.num_scripts)
				warband->script_manager.scripts[conn->m_failure_script_no].execute(num_params, params);
		}
		else
		{
			if (conn->m_success_script_no >= 0 && conn->m_success_script_no < warband->script_manager.num_scripts)
			{
				if (!conn->m_raw)
				{
					int num_parts;
					rgl::string *parts = conn->m_response.split('|', num_parts);
					int register_no = 0;
					int string_register_no = 0;

					for (int j = 0; j < num_parts; ++j)
					{
						int value;

						bool is_integer = conn->m_vanilla_reply ? ParseVanillaReplyInteger(parts[j], value) : ParseAdvancedReplyInteger(parts[j], value);

						if (is_integer)
						{
							if (register_no < NUM_REGISTERS)
								warband->basic_game.registers[register_no++] = value;
						}
						else
						{
							if (string_register_no < NUM_REGISTERS)
								warband->basic_game.string_registers[string_register_no++] = parts[j];
						}
					}

					rgl::_delete_vec(parts);
					num_params = 2;
					params[0] = register_no;
					params[1] = string_register_no;
				}
				else
				{
					num_params = 0;
					warband->basic_game.string_registers[0] = conn->m_response;
				}

				warband->script_manager.scripts[conn->m_success_script_no].execute(num_params, params);
			}
		}

		delete conn;
		m_http_connections.pop_front();
	}

	LeaveCriticalSection(&m_http_critical_section);
}

int WSENetworkContext::MbnetGetSizeInBits(int value)
{
	int size = 0;

	do
	{
		size++;
		value >>= 1;
	} while (value);

	return size;
}

void WSENetworkContext::OnCreateMbnetHost()
{
	if (m_break_compat && warband->network_manager.num_bits_item_kind > warband->network_manager.num_bits_scene_prop)
		warband->network_manager.num_bits_scene_prop = warband->network_manager.num_bits_item_kind;

	if (m_ogp_server)
		m_ogp_server->Start();
#if defined WARBAND_DEDICATED
	if (m_rcon_server)
		m_rcon_server->Start();
#endif
}

void WSENetworkContext::OnDestroyMbnetHost()
{
	if (m_ogp_server)
		m_ogp_server->Stop();
#if defined WARBAND_DEDICATED
	if (m_rcon_server)
		m_rcon_server->Stop();
#endif
}

void WSENetworkContext::OnCheckUrlReplies()
{
	HandleHTTPReplies();

	if (m_ogp_server)
		m_ogp_server->Run();
	
	WSE->SendContextEvent(this, OnFrame);
}

bool WSENetworkContext::OnClientNetworkMessageReceived(int type, int player_no, wb::network_buffer *nbuf, int seq, int cur_seq)
{
#if defined WARBAND
	switch (type)
	{
	case wb::mce_server_options:
		{
			if (!m_break_compat)
				return true;
			
			int is_wse_event = nbuf->extract_uint32(1);

			if (is_wse_event)
				break;

			int control_block_dir = nbuf->extract_uint32(1);
			int ghost_mode = nbuf->extract_uint32(2);
			int combat_speed = nbuf->extract_uint32(3);
			int horse_ff = nbuf->extract_uint32(1);
			int show_xhair = nbuf->extract_uint32(1);

			if (seq > cur_seq)
			{
				warband->network_manager.control_block_dir = control_block_dir;
				warband->network_manager.ghost_mode = ghost_mode;
				warband->network_manager.combat_speed = combat_speed;
				m_horse_ff = horse_ff != 0;
				m_show_xhair = show_xhair != 0;
			}
			
			return false;
		}
		break;
	case wb::mce_player_info:
		{
			if (!m_break_compat)
				return true;

			int player_no = nbuf->extract_int32(warband->network_manager.num_bits_player, -1);
			std::string name = nbuf->extract_string(256);
			int skin_no = nbuf->extract_uint32(m_num_bits_skin);
			int banner_no = nbuf->extract_int32(10, -1);
			unsigned __int64 face_keys_1 = nbuf->extract_uint64(64);
			unsigned __int64 face_keys_2 = nbuf->extract_uint64(64);
			unsigned __int64 face_keys_3 = nbuf->extract_uint64(64);
			unsigned __int64 face_keys_4 = nbuf->extract_uint64(64);
			int team_no = nbuf->extract_int32(warband->network_manager.num_bits_team, -1);
			int troop_no = nbuf->extract_int32(warband->network_manager.num_bits_troop, -1);

			if (player_no < 0 || player_no >= NUM_NETWORK_PLAYERS)
				return false;

			if (seq > cur_seq)
			{
				wb::network_player *player = &warband->multiplayer_data.players[player_no];

				player->clear();
				player->set_status(wb::nps_active);
				player->name = name;
				player->troop_no = troop_no;
				player->skin_no = skin_no;
				player->banner_no = banner_no;
				player->team_no = team_no;
				player->ready = 1;
				player->face_keys.keys[0] = face_keys_1;
				player->face_keys.keys[1] = face_keys_2;
				player->face_keys.keys[2] = face_keys_3;
				player->face_keys.keys[3] = face_keys_4;
			}
			
			return false;
		}
	case wb::mce_gold:
		{
			if (!m_break_compat)
				return true;

			int gold = nbuf->extract_uint32(30);

			if (seq > cur_seq)
			{
				wb::multiplayer_data *data = &warband->multiplayer_data;
				data->players[data->my_player_no].gold = gold;
			}

			return false;
		}
	case wb::mce_server_info_steam:
	case wb::mce_server_info:
		{
			wb::multiplayer_server server;

			server.name = nbuf->extract_string(50);
			server.compatible_game_version = nbuf->extract_uint32(14);

			unsigned int compat_version = 0;
			
			if (server.compatible_game_version & (1 << 13))
				compat_version = (server.compatible_game_version - m_compatible_multiplayer_version_no) & ~(1 << 13);
			
			if (compat_version > 0)
			{
				if (!m_break_compat)
					server.compatible_game_version = 0;
				else if (compat_version < WSE_NETCODE_VERSION)
					server.compatible_game_version = 0;
				else if (compat_version > WSE_NETCODE_VERSION)
					server.compatible_game_version = 9999;
				else
					server.compatible_game_version = m_compatible_multiplayer_version_no;
			}
			else if (m_break_compat)
			{
				server.compatible_game_version = 0;
			}
						
			server.compatible_module_version = nbuf->extract_uint32(14);
			server.module_name = nbuf->extract_string(50);
			server.site_no = nbuf->extract_uint16(16);
			server.game_type_name = nbuf->extract_string(50);
			server.mission_template_no = nbuf->extract_uint16(16);
			server.map_name = nbuf->extract_string(50);
			server.players = nbuf->extract_int32(warband->network_manager.num_bits_player, -1);
			server.max_players = nbuf->extract_int32(warband->network_manager.num_bits_player, -1);
			server.passworded = nbuf->extract_uint32(1);
			server.dedicated = nbuf->extract_uint32(1);

			while (nbuf->extract_uint32(1))
			{
				server.module_settings.push_back(nbuf->extract_int32(32, 0x80000000));
			}

			nbuf->extract_float(10, 0, 0.001f);
						
			if (type == wb::mce_server_info_steam)
				server.vac_id = nbuf->extract_uint64(64);

			if (server.vac_id != 0)
				server.compatible_game_version = 0;

			wb::multiplayer_data &mpdata = warband->multiplayer_data;
			wb::network_player &player = mpdata.players[player_no];
			
			if (seq > cur_seq && mpdata.searching_servers && (!m_filter_mods || server.module_name == warband->cur_module_name))
			{
				bool found = false;

				if (mpdata.servers_temp.size())
				{
					for (int i = 0; i < mpdata.servers_temp.size(); ++i)
					{
						wb::multiplayer_server &cur_server = mpdata.servers_temp[i];

						if (cur_server.ip == inet_ntoa(player.mbnet_peer.address.ip) && cur_server.port == player.mbnet_peer.address.port)
						{
							found = true;
							break;
						}
					}
				}

				if (!found)
				{
					server.ip = inet_ntoa(player.mbnet_peer.address.ip);
					server.port = player.mbnet_peer.address.port;

					if (player.num_pings <= 0)
					{
						float offset = server.compatible_game_version < 1121 ? 0.0f : 0.2f;

						server.ping = (int)((nbuf->receive_time - player.ping_send_time - offset) * 1000.0f);
						
						if (server.ping < 0)
							server.ping = 0;
					}
					else
					{
						server.ping = player.ping_total_time / player.num_pings;
					}

					mpdata.servers_temp.push_back(server);

					if (warband->network_manager.cur_downloaded_objects > 0)
						warband->network_manager.cur_downloaded_objects--;

					for (int i = mpdata.server_list.size(); i < mpdata.servers_temp.size(); ++i)
					{
						mpdata.server_list.push_back(mpdata.servers_temp[i]);
					}
				}
			}

			mpdata.disconnected_player_nos.push_back(player_no);
			return false;
		}
	default:
		return type >= 0 && type <= 63;
	}

	if (type != wb::mce_server_options)
		return false;
	
	unsigned short my_type = nbuf->extract_uint16(MM_EVENT_BITS);

	switch (my_type)
	{
	case MultiplayerMessage:
		ReceiveMultiplayerMessage(nbuf, player_no, seq, cur_seq);
		break;
	case PlayerSetSkinNoClientMessage:
		{
			int player_no = nbuf->extract_int32(warband->network_manager.num_bits_player, -1);
			int skin_no = nbuf->extract_int32(m_num_bits_skin);

			if (player_no < 0 || player_no >= NUM_NETWORK_PLAYERS)
				return false;

			wb::network_player *player = &warband->multiplayer_data.players[player_no];

			if (seq > cur_seq && player->is_active())
			{
				player->skin_no = skin_no;
			}
		}
		break;
	case PlayerStopControllingAgentMessage:
		{
			int player_no = nbuf->extract_int32(warband->network_manager.num_bits_player, -1);

			if (player_no < 0 || player_no >= NUM_NETWORK_PLAYERS)
				return false;

			wb::network_player *player = &warband->multiplayer_data.players[player_no];

			if (seq > cur_seq && player->is_active())
			{
				if (warband->cur_mission->agents.is_valid_index(player->agent_no))
				{
					wb::agent *agent = &warband->cur_mission->agents[player->agent_no];

					agent->player_no = -1;
					agent->controller = wb::ac_bot;
				}

				player->agent_no = -1;
				player->has_agent = false;
			}
		}
		break;
	default:
		return false;
	}
	
#endif
	return false;
}

bool WSENetworkContext::OnServerNetworkMessageReceived(int type, int player_no, wb::network_buffer *nbuf, int seq, int cur_seq)
{
	switch (type)
	{
	case wb::mse_wse_event:
		{
			if (!m_break_compat)
				return false;
		}
		break;
	case wb::mse_server_info_request_steam:
	case wb::mse_server_info_request:
		{		
			unsigned short player_slot_no = nbuf->extract_uint16(16);
			wb::basic_game &basic_game = warband->basic_game;
			wb::multiplayer_data &mpdata = warband->multiplayer_data;
			wb::network_player &player = mpdata.players[player_no];
			wb::multiplayer_event evt;
			wb::network_buffer nbuf;
	
			if (seq > cur_seq && player_no < NUM_NETWORK_PLAYERS)
			{
				player.mbnet_peer.u1 = player_slot_no;
				player.events.clear();
				evt.type = wb::mce_server_info_steam;
				evt.priority = 2;
				rgl::string server_name = mpdata.server_name;
#if defined WARBAND_DEDICATED
				unsigned int peer_ip = ntohl(player.mbnet_peer.address.ip.s_addr);
				std::string localized_server_name;
				if (GetLocalizedServerName(peer_ip, false, localized_server_name))
					server_name = localized_server_name;

				// Log UDP server-info queries (request/reply type, peer IP, GeoIP country/language, sent server name) when bGeoLog is enabled.
				if (m_geo_log_enabled)
				{
					std::string log_country = "unknown";
					std::string log_language = "-";

					if (WSEGeoIPIsPrivateIPv4(peer_ip))
					{
						log_country = "private";
					}
					else if (m_geoip.LookupCountry(peer_ip, log_country))
					{
						log_language = WSEGeoIPLanguageForCountry(log_country);

						if (log_language.empty())
							log_language = "-";
					}
					else
					{
						log_country = "unknown";
					}

					WSE->Log.Info("ServerInfoDebug: request=%s reply=%s ip=%s country=%s language=%s server_name=%s",
						type == wb::mse_server_info_request_steam ? "mse_server_info_request_steam" : "mse_server_info_request",
						evt.type == wb::mce_server_info_steam ? "mce_server_info_steam" : "mce_server_info",
						inet_ntoa(player.mbnet_peer.address.ip),
						log_country.c_str(),
						log_language.c_str(),
						server_name.c_str());
				}
#endif
				nbuf.pack_string(server_name, 50);
				
				if (m_break_compat)
					nbuf.pack_uint32((m_compatible_multiplayer_version_no + WSE_NETCODE_VERSION) | (1 << 13), 14);
				else
					nbuf.pack_uint32(m_compatible_multiplayer_version_no, 14);
				
				nbuf.pack_uint32(warband->compatible_module_version, 14);
				nbuf.pack_string(warband->cur_module_name, 50);
				nbuf.pack_uint16(mpdata.cur_site_no, 16);
				warband->cur_game->execute_script(SCRIPT_GAME_GET_SCENE_NAME, mpdata.cur_site_no);
				nbuf.pack_string(basic_game.string_registers[0], 50);
				nbuf.pack_uint16(mpdata.cur_mission_template_no, 16);
				warband->cur_game->execute_script(SCRIPT_GAME_GET_MISSION_TEMPLATE_NAME, mpdata.cur_mission_template_no);
				nbuf.pack_string(basic_game.string_registers[0], 50);
				nbuf.pack_int32(mpdata.num_active_players, warband->network_manager.num_bits_player, -1);
				nbuf.pack_int32(mpdata.max_num_private_players, warband->network_manager.num_bits_player, -1);
				nbuf.pack_uint32(mpdata.server_password.length() > 0, 1);
#if defined WARBAND
				nbuf.pack_uint32(0, 1);
#elif defined WARBAND_DEDICATED
				nbuf.pack_uint32(1, 1);
#endif
				
				int index = 0;
	
				do
				{
					basic_game.trigger_result = 0;
					warband->cur_game->execute_script(SCRIPT_GAME_GET_MULTIPLAYER_SERVER_OPTION_FOR_MISSION_TEMPLATE, mpdata.cur_mission_template_no, index++);

					if (basic_game.trigger_result)
					{
						nbuf.pack_uint32(1, 1);
						nbuf.pack_int32((int)basic_game.registers[0], 32);
					}
					else
					{
						nbuf.pack_int32(0, 1);
					}
				}
				while (basic_game.trigger_result);
				
				double time_diff = wb::functions::DXUtil_Timer(wb::TIMER_GETAPPTIME) - nbuf.receive_time;

				if (nbuf.receive_time <= 0.0 || time_diff <= 0.0)
					nbuf.pack_float(0.0f, 10, 0, 0.001f);
				else
					nbuf.pack_float(time_diff < 1.0 ? (float)time_diff : 1.0f, 10, 0, 0.001f);

				if (type == wb::mse_server_info_request_steam)
					nbuf.pack_uint64(0, 64);
	
				evt.add_buffer(nbuf);
				player.send_one_time_event(evt);
			}
			
			return false;
		}
	default:
		return type >= 0 && type <= 21;
	}
	
	if (type != wb::mse_wse_event)
		return false;
	
	unsigned short my_type = nbuf->extract_uint16(MM_EVENT_BITS);

	switch (my_type)
	{
	case MultiplayerMessage:
		ReceiveMultiplayerMessage(nbuf, player_no, seq, cur_seq);
		break;
	case RemoteScriptMessage:
		ReceiveRemoteScript(nbuf, player_no, seq, cur_seq);
		break;
	default:
		return false;
	}
	
	return false;
}

void WSENetworkContext::OnPopulateServerOptionsServerEvent(wb::multiplayer_event *evt)
{
	PopulateServerOptionsServerEvent(evt);
}

#if defined WARBAND_DEDICATED
static bool GetCurrentHttpPeerIPv4(unsigned int &ipv4_host_order)
{
	if (!warband)
		return false;

	const rgl::x86_register_set *registers = rgl::register_store::current_set;
	if (!registers)
		return false;

	uintptr_t request_address = (uintptr_t)registers->edi;
	uintptr_t first_address = (uintptr_t)&warband->network_manager.server_info_requests[0];
	uintptr_t end_address = first_address + sizeof(warband->network_manager.server_info_requests);

	if (request_address < first_address || request_address >= end_address)
		return false;

	if ((request_address - first_address) % sizeof(wb::server_info_request) != 0)
		return false;

	// The engine's server_info_request stores the peer sockaddr_in at +4;
	// sin_family is at +4 and sin_addr (network byte order) is at +8.
	const unsigned char *entry = (const unsigned char *)request_address;
	const sockaddr_in *peer = (const sockaddr_in *)(entry + 4);

	if (peer->sin_family != AF_INET)
		return false;

	ipv4_host_order = ntohl(peer->sin_addr.s_addr);
	return true;
}
#endif

void WSENetworkContext::XmlGetServerInfo(rgl::string &info)
{
	unsigned int http_peer_ip = 0;
	bool has_http_peer = false;
#if defined WARBAND_DEDICATED
	has_http_peer = GetCurrentHttpPeerIPv4(http_peer_ip);
#endif

	if (WSE->Game.HasScript(WSE_SCRIPT_GET_SERVER_INFO))
	{
		warband->basic_game.trigger_result = 0;
		warband->basic_game.result_string.clear();
		WSE->Game.ExecuteScript(WSE_SCRIPT_GET_SERVER_INFO, 0);
		if (warband->basic_game.trigger_result)
		{
			info = warband->basic_game.result_string;
			return;
		}
	}

	tinyxml2::XMLPrinter printer;
	printer.OpenElement("ServerStats");

	std::string server_name = warband->multiplayer_data.server_name.c_str();
#if defined WARBAND_DEDICATED
	if (has_http_peer)
	{
		std::string localized_server_name;
		if (GetLocalizedServerName(http_peer_ip, true, localized_server_name))
			server_name = localized_server_name;
	}
#endif

	printer.OpenElement("Name");
	printer.PushText(server_name.c_str());
	printer.CloseElement();

	printer.OpenElement("ModuleName");
	printer.PushText(warband->cur_module_name.c_str());
	printer.CloseElement();

	printer.OpenElement("MultiplayerVersionNo");
	printer.PushText(m_compatible_multiplayer_version_no);
	printer.CloseElement();

	printer.OpenElement("ModuleVersionNo");
	printer.PushText(warband->module_version);
	printer.CloseElement();

	printer.OpenElement("MapID");
	printer.PushText(warband->multiplayer_data.cur_site_no);
	printer.CloseElement();

	warband->basic_game.string_registers[0].clear();
	warband->cur_game->execute_script(SCRIPT_GAME_GET_SCENE_NAME, warband->multiplayer_data.cur_site_no);
	printer.OpenElement("MapName");
	printer.PushText(warband->basic_game.string_registers[0].c_str());
	printer.CloseElement();

	printer.OpenElement("MapTypeID");
	printer.PushText(warband->multiplayer_data.cur_mission_template_no);
	printer.CloseElement();

	warband->basic_game.string_registers[0].clear();
	warband->cur_game->execute_script(SCRIPT_GAME_GET_MISSION_TEMPLATE_NAME, warband->multiplayer_data.cur_mission_template_no);
	printer.OpenElement("MapTypeName");
	printer.PushText(warband->basic_game.string_registers[0].c_str());
	printer.CloseElement();

	printer.OpenElement("NumberOfActivePlayers");
	printer.PushText(warband->multiplayer_data.num_active_players);
	printer.CloseElement();

	printer.OpenElement("MaxNumberOfPlayers");
	printer.PushText(warband->multiplayer_data.max_num_players);
	printer.CloseElement();

	printer.OpenElement("HasPassword");
	printer.PushText((warband->multiplayer_data.server_password.length() > 0) ? "Yes" : "No");
	printer.CloseElement();

	printer.OpenElement("IsDedicated");
#if defined WARBAND
	printer.PushText("No");
#elif defined WARBAND_DEDICATED
	printer.PushText("Yes");
#endif
	printer.CloseElement();

	printer.OpenElement("HasSteamAntiCheat");
	printer.PushText((warband->network_manager.anti_cheat > 0) ? "Yes" : "No");
	printer.CloseElement();

	printer.OpenElement("WSE");
	printer.PushText(WSE_VERSION);
	printer.CloseElement();

	std::string module_setting;
	int index = 0;
	do
	{
		warband->basic_game.trigger_result = 0;
		warband->cur_game->execute_script(SCRIPT_GAME_GET_MULTIPLAYER_SERVER_OPTION_FOR_MISSION_TEMPLATE, warband->multiplayer_data.cur_mission_template_no, index);

		if (warband->basic_game.trigger_result)
		{
			module_setting = "ModuleSetting" + std::to_string(index);
			printer.OpenElement(module_setting.c_str());
			printer.PushText(warband->basic_game.registers[0]);
			printer.CloseElement();
		}
		index++;

	} while (warband->basic_game.trigger_result);

	printer.CloseElement();

	std::string xml = printer.CStr();
	std::string response = "HTTP/1.1 200 OK\r\nVersion: HTTP/1.1\r\nContent-Type: text/xml; charset=utf-8\r\nContent-Length: " + std::to_string(xml.length()) + "\r\n\r\n" + xml;

	info = response.c_str();
}

int WSENetworkContext::GetSkinSizeInBits()
{
	return m_num_bits_skin;
}
