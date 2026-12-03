#include "./NetWork/CNetServer.h"
#include "./NetWork/CNetChatServer.h"

#include "Log/CLog.h"
#include "ZoneManager/CZoneManager.h"
#include "./Http/CHttpApiClient.h"
#include <cstdio>


CApiClient g_HttpClient;

int main()
{
	if (g_Net.Initializer(7799, 3) != 0)
		return 1;
	if (g_ChatNet.Initializer(7800, 1) != 0)
		return 1;

	// Start world threads only after all runtime components are initialized.
	g_ZoneManager.StartMainWorld();
	
	g_Net.Start();
	g_ChatNet.Start();

#ifdef __LOGIN_SERVER__
	g_HttpClient.Start();
	g_HttpClient.Wait();
#endif // __LOGIN_SERVER__
	
	g_Net.Wait();
	g_ChatNet.Wait();

	Sleep(10 * 1000);
	return 0;
}
