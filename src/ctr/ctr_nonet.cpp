// Offline (NO_NETWORK) stubs for the DSi LAN/Wi-Fi modules when built for the
// 3DS. Mirrors src/dsi/net/NtrNoNet.cpp (plain DS no-net build) and adds the
// symbols the shared engine references unconditionally.

#include "dsi/net/DsiLanHooks.h"
#include "dsi/net/DsiLanSync.h"
#include "dsi/net/DsiLocalLink.h"
#include "dsi/net/DsiNetworkSocket.h"
#include "dsi/net/DsiPacketStream.h"

bool g_dsiLanSuppressSpawns = false;
void (*g_dsiLanEntitySpawned)(Entity *) = nullptr;
bool (*g_dsiLanMirrorAttacked)(EntityLiving *, Entity *, int) = nullptr;
void (*g_dsiLanItemPickedUp)(EntityItem *) = nullptr;
void (*g_dsiLanBodyHurt)(EntityOtherPlayerMP *, Entity *, int) = nullptr;

void DsiLocalLink::startHost() {}
void DsiLocalLink::startGuest() {}
void DsiLocalLink::stop() {}
void DsiLocalLink::stopWithReason(const char *) {}
void DsiLocalLink::tick() {}
void DsiLocalLink::service() {}
DsiLocalLink::State DsiLocalLink::state() { return Off; }
bool DsiLocalLink::isHost() { return false; }
const char *DsiLocalLink::failureText() { return ""; }
int DsiLocalLink::peerCount() { return 0; }
int DsiLocalLink::hostCount() { return 0; }
bool DsiLocalLink::hostEntryAt(int, HostEntry &out) { out = HostEntry{}; return false; }
bool DsiLocalLink::joinHost(int) { return false; }
unsigned DsiLocalLink::peerMask() { return 0; }
bool DsiLocalLink::streamReady(int) { return false; }
std::size_t DsiLocalLink::streamWrite(int, const void *, std::size_t) { return 0; }
std::size_t DsiLocalLink::streamRead(int, void *, std::size_t) { return 0; }
std::size_t DsiLocalLink::streamFree(int) { return 0; }
std::size_t DsiLocalLink::streamBacklog(int) { return 0; }
unsigned DsiLocalLink::peerGeneration(int) { return 0; }

void DsiLanSync::tick(Minecraft *) {}
void DsiLanSync::afterTick(Minecraft *) {}
void DsiLanSync::frame() {}
void DsiLanSync::onLeavingWorld(World *, bool) {}
void DsiLanSync::shutdown() {}
bool DsiLanSync::welcomeReady() { return false; }
void DsiLanSync::startGuestWorld(Minecraft *) {}
bool DsiLanSync::peerConnected() { return false; }
int DsiLanSync::playersInSession() { return 1; }
const char *DsiLanSync::peerName() { return ""; }
void DsiLanSync::localSaid(const std::string &) {}

bool DsiNetworkSocket::ensureWifiReady() { return false; }
void DsiNetworkSocket::releaseWifi() {}
bool DsiNetworkSocket::wifiLibraryUp() { return false; }
void DsiNetworkSocket::noteLocalLinkUsed() {}
void DsiNetworkSocket::startWifi() {}
DsiNetworkSocket::WifiState DsiNetworkSocket::wifiState() { return WifiState::Off; }
std::string DsiNetworkSocket::wifiStatusText() { return "No network on this build"; }
bool DsiNetworkSocket::connect(const std::string &, int) { return false; }
void DsiNetworkSocket::close() {}
bool DsiNetworkSocket::recvAvailable(std::vector<byte_t> &) { return false; }
std::string DsiNetworkSocket::lastError() { return "no network on this build"; }
unsigned DsiNetworkSocket::bytesSent() { return 0; }
unsigned DsiNetworkSocket::bytesReceived() { return 0; }
void DsiNetworkSocket::noteSent(unsigned) {}
bool DsiNetworkSocket::legacyPing(const std::string &, int, std::string &response)
{
    response.clear();
    return false;
}

DsiRecvStreamBuf::int_type DsiRecvStreamBuf::underflow() { return traits_type::eof(); }
std::streamsize DsiSendStreamBuf::xsputn(const char *, std::streamsize n) { return n; }
DsiSendStreamBuf::int_type DsiSendStreamBuf::overflow(int_type ch) { return ch; }
bool DsiSendStreamBuf::sendPending(int) { return false; }
