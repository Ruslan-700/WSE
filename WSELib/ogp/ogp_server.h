#ifndef __OGP_SERVER_H__
#define __OGP_SERVER_H__

#include "ogp.h"

#ifdef __cplusplus
extern "C" {
#endif

// Callback functions
extern void OGP_SendTo(const void* pBuf, size_t BufLen, void* SockAddr, int SockAddrLen, void* lpUser);
extern void OGP_UpdateServerData(ogp_serverdata_t* pServerData);
extern EOGP_Banned OGP_IsBanned(void* SockAddr, int SockAddrLen);
// Fills OutHostName with the localized server name for SockAddr (or DefaultHostName);
// returns 1 if the localized name was used, 0 otherwise.
extern int OGP_GetLocalizedHostName(const void* SockAddr, int SockAddrLen, const char* DefaultHostName, char* OutHostName, int OutHostNameLen);

// Returns 1 if it is a udp packet for ogp oder false if not
// SockAddr should contain a sockaddr structure of 3.3BSD-Based-Systems
int OGP_ReceiveFrom(const void* pBuf, size_t BufLen, void* SockAddr, int SockAddrLen, void* lpUser); 


#ifdef __cplusplus
}
#endif

#endif
