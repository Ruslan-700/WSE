#pragma once

#include <deque>
#include <map>
#include "WSEContext.h"
#include "WSEGeoIP.h"
#include "WSEOGPServer.h"
#include "WSERCONServer.h"
#include "warband.h"

#define MM_EVENT_BITS 4
#define MM_SIZE_BITS 12
#define MM_MESSAGE_BITS 8
#define MM_STRING_LEN 300
#define MM_TRANSF_BITS 12
#define MM_TRANSF_OFF -1.01f
#define MM_TRANSF_MULT 0.0005f
#define MM_TRANSL_GLOBAL_BITS 17
#define MM_TRANSL_GLOBAL_OFF -50.0f
#define MM_TRANSL_GLOBAL_MULT 0.01f
#define MM_TRANSL_LOCAL_BITS 10
#define MM_TRANSL_LOCAL_OFF -10.0f
#define MM_TRANSL_LOCAL_MULT 0.02f
#define MM_FACE_KEY_BITS 64

struct HTTPConnection
{
	rgl::string m_url;
	rgl::string m_user_agent;
	rgl::string m_response;
	int m_success_script_no;
	int m_failure_script_no;
	int m_timeout;
	bool m_failed;
	bool m_raw;
	bool m_post;
	rgl::string m_post_data;
	bool m_vanilla_reply = false; // send_message_to_url: a failed request is answered with "ERROR", parts are parsed as vanilla does
};

enum WSENetworkEventType
{
	MultiplayerMessage,
	PlayerSetSkinNoClientMessage,
	RemoteScriptMessage,
	PlayerStopControllingAgentMessage,
};

DWORD WINAPI HTTPRequestThread(LPVOID param);
void StartHTTPRequest(HTTPConnection *conn); // takes ownership; if no thread starts, the request fails

class WSENetworkContext : public WSEContext
{
public:
	WSENetworkContext();
	
protected:
	virtual void OnLoad();
	virtual void OnUnload();
	virtual void OnEvent(WSEContext *sender, WSEEvent evt, void *data);

public:
	virtual bool http_request(const rgl::string &url, rgl::string &response, rgl::string &user_agent, int timeout);
	virtual bool http_post_request(const rgl::string &url, rgl::string &response, rgl::string &user_agent, int timeout, rgl::string &post_data);
	bool IsNetworkCompatible() const;
	virtual void ReceiveMultiplayerMessage(wb::network_buffer *nbuf, int player_no, int seq = 1, int cur_seq = 0);
	void PopulateServerOptionsServerEvent(wb::multiplayer_event *evt);
	virtual bool GetHorseFriendlyFire() const;
	virtual void SetHorseFriendlyFire(bool value);
	virtual bool GetShowCrosshair() const;
	virtual void SetShowCrosshair(bool value);
	void SendRemoteScript(wb::script *script, int num_params, int *params);
	virtual void ReceiveRemoteScript(wb::network_buffer *nbuf, int player_no, int seq = 1, int cur_seq = 0);
	void HandleHTTPReplies();
	int MbnetGetSizeInBits(int value);
#if defined WARBAND_DEDICATED
	bool HandleSetLocalizedServerNameCommand(const rgl::string &command_line, std::string &result);
	bool GetLocalizedServerName(unsigned int ipv4_host_order, bool http, std::string &name);
	void LoadServerNameLocalization();
#endif

private:
	void BroadcastServerOptions();
	void OnCreateMbnetHost();
	void OnDestroyMbnetHost();
	void OnCheckUrlReplies();
	bool OnClientNetworkMessageReceived(int type, int player_no, wb::network_buffer *nbuf, int seq, int cur_seq);
	bool OnServerNetworkMessageReceived(int type, int player_no, wb::network_buffer *nbuf, int seq, int cur_seq);
	void OnPopulateServerOptionsServerEvent(wb::multiplayer_event *evt);
	void XmlGetServerInfo(rgl::string &info);
	int GetSkinSizeInBits();

public:
	wb::network_buffer *m_cur_nbuf;
	std::deque<HTTPConnection *> m_http_connections;
	CRITICAL_SECTION m_http_critical_section;
#if defined WARBAND_DEDICATED
	WSERCONServer *m_rcon_server;
#endif
	int m_compatible_multiplayer_version_no;
	int m_num_bits_skin;

private:
	WSEOGPServer *m_ogp_server;
	bool m_break_compat;
	bool m_remote_scripting;
	bool m_filter_mods;
	bool m_horse_ff;
	bool m_show_xhair;
#if defined WARBAND_DEDICATED
	WSEGeoIP m_geoip;
	std::map<std::string, std::string> m_localized_server_names;
	CRITICAL_SECTION m_localized_server_name_critical_section;
	bool m_server_name_localization_loaded;
	bool m_server_name_localization_udp_enabled;
	bool m_server_name_localization_http_enabled;
	bool m_geo_log_enabled;
#endif
};
