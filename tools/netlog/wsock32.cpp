// pxnet: wsock32.dll para a pasta do PickUp Express. Repassa tudo para o wsock32 do Windows e:
//  - corrige a entrada no multiplayer pela internet/VPN (Radmin): ver x_gethostbyaddr;
//  - com pxnet-log.txt na pasta, grava em pxnet.log cada chamada de rede do jogo (endereço, porta e
//    o começo do pacote);
//  - com pxnet-so-radmin.txt na pasta, só fala com endereços 26.x.x.x (teste).
//
// Uso: copiar wsock32.dll para a pasta do Pickup.exe. Para tirar, apagar o arquivo.
#define PXNET_VERSION "1.0"
#define WIN32_LEAN_AND_MEAN
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <cstdio>
#include <share.h>
#include <cstdarg>
#include <cstring>

namespace {

HMODULE g_real = nullptr;
FILE* g_log = nullptr;
CRITICAL_SECTION g_cs;
LARGE_INTEGER g_freq, g_t0;
LONG g_recv_count = 0;
bool g_ready = false;
// Modo "só Radmin" (arquivo pxnet-so-radmin.txt na pasta do jogo): o jogo só fala com endereços 26.x.x.x,
// como se o outro PC estivesse em outra cidade. Pacotes de/para a rede local são descartados.
bool g_only_radmin = false;

bool allowed(const sockaddr* sa) {
    if (!g_only_radmin || !sa || sa->sa_family != AF_INET) return true;
    const unsigned char* b = reinterpret_cast<const unsigned char*>(&reinterpret_cast<const sockaddr_in*>(sa)->sin_addr);
    if (b[0] == 26 || b[0] == 127) return true;
    if (b[0] == 255 && b[1] == 255 && b[2] == 255 && b[3] == 255) return true;  // broadcast
    return b[0] == 0 && b[1] == 0 && b[2] == 0 && b[3] == 0;
}

void init();
INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;
BOOL CALLBACK init_cb(PINIT_ONCE, PVOID, PVOID*) {
    init();
    return TRUE;
}

// Carrega o wsock32 do Windows na primeira chamada (fora do DllMain, que não pode carregar DLLs com segurança).
template <class T> T real(const char* name) {
    if (g_ready) return reinterpret_cast<T>(GetProcAddress(g_real, name));
    InitOnceExecuteOnce(&g_once, init_cb, nullptr, nullptr);
    return reinterpret_cast<T>(GetProcAddress(g_real, name));
}

void logf(const char* fmt, ...) {
    if (!g_log) return;
    DWORD saved = GetLastError();  // WSAGetLastError é o GetLastError: o log não pode mudar o erro que o jogo lê
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double t = double(now.QuadPart - g_t0.QuadPart) / double(g_freq.QuadPart);
    EnterCriticalSection(&g_cs);
    fprintf(g_log, "[%9.3f] t%-5lu ", t, GetCurrentThreadId());
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
    LeaveCriticalSection(&g_cs);
    SetLastError(saved);
}

// "26.1.2.3:1234" a partir de um sockaddr
void addr_str(const sockaddr* sa, int len, char* out, size_t cap) {
    if (!sa || len < (int)sizeof(sockaddr_in) || sa->sa_family != AF_INET) {
        snprintf(out, cap, "(sem endereço)");
        return;
    }
    const sockaddr_in* in = reinterpret_cast<const sockaddr_in*>(sa);
    const unsigned char* b = reinterpret_cast<const unsigned char*>(&in->sin_addr);
    snprintf(out, cap, "%u.%u.%u.%u:%u", b[0], b[1], b[2], b[3], ntohs(in->sin_port));
}

// primeiros bytes em hex + texto legível
void dump(const char* buf, int len, char* out, size_t cap) {
    int n = len < 48 ? len : 48;
    size_t pos = 0;
    for (int i = 0; i < n && pos + 4 < cap; ++i)
        pos += snprintf(out + pos, cap - pos, "%02x", (unsigned char)buf[i]);
    if (pos + 4 < cap) pos += snprintf(out + pos, cap - pos, " |");
    for (int i = 0; i < n && pos + 2 < cap; ++i) {
        unsigned char c = (unsigned char)buf[i];
        out[pos++] = (c >= 32 && c < 127) ? (char)c : '.';
    }
    if (pos + 1 < cap) out[pos++] = '|';
    out[pos < cap ? pos : cap - 1] = 0;
}

const char* optname(int level, int opt) {
    if (level == SOL_SOCKET) {
        switch (opt) {
        case SO_BROADCAST: return "SO_BROADCAST";
        case SO_REUSEADDR: return "SO_REUSEADDR";
        case SO_RCVBUF: return "SO_RCVBUF";
        case SO_SNDBUF: return "SO_SNDBUF";
        case SO_RCVTIMEO: return "SO_RCVTIMEO";
        case SO_SNDTIMEO: return "SO_SNDTIMEO";
        case SO_KEEPALIVE: return "SO_KEEPALIVE";
        }
    }
    return "?";
}

void log_adapters() {
    char host[256] = {};
    using gethostname_t = int(WSAAPI*)(char*, int);
    WSADATA wd;
    auto startup = real<int(WSAAPI*)(WORD, LPWSADATA)>("WSAStartup");
    auto cleanup = real<int(WSAAPI*)()>("WSACleanup");
    if (startup && startup(MAKEWORD(1, 1), &wd) == 0) {
        if (auto gh = real<gethostname_t>("gethostname")) gh(host, sizeof host);
        logf("computador: %s", host);
        if (auto ghbn = real<hostent*(WSAAPI*)(const char*)>("gethostbyname")) {
            if (hostent* he = ghbn(host)) {
                for (int i = 0; he->h_addr_list[i]; ++i) {
                    const unsigned char* b = reinterpret_cast<const unsigned char*>(he->h_addr_list[i]);
                    logf("  IP %d do gethostbyname(computador): %u.%u.%u.%u%s", i + 1, b[0], b[1], b[2], b[3],
                         i == 0 ? "  <- o jogo provavelmente usa este" : "");
                }
            }
        }
        cleanup();
    }
    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size == 0) return;
    auto* info = static_cast<IP_ADAPTER_INFO*>(HeapAlloc(GetProcessHeap(), 0, size));
    if (info && GetAdaptersInfo(info, &size) == NO_ERROR) {
        for (IP_ADAPTER_INFO* a = info; a; a = a->Next)
            for (IP_ADDR_STRING* ip = &a->IpAddressList; ip; ip = ip->Next)
                if (strcmp(ip->IpAddress.String, "0.0.0.0") != 0)
                    logf("  placa: %-40s %s / %s", a->Description, ip->IpAddress.String, ip->IpMask.String);
    }
    if (info) HeapFree(GetProcessHeap(), 0, info);
}

// caminho de um arquivo na pasta do Pickup.exe
void game_file(const char* name, char* out) {
    GetModuleFileNameA(nullptr, out, MAX_PATH);
    if (char* slash = strrchr(out, '\\')) strcpy_s(slash + 1, MAX_PATH - (slash + 1 - out), name);
}

bool game_file_exists(const char* name) {
    char path[MAX_PATH];
    game_file(name, path);
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

// No DllMain: só lê as opções e abre o log (CreateFile é seguro ali). Carregar DLLs fica para init().
// Opções, por arquivos na pasta do jogo:
//   pxnet-log.txt        grava o pxnet.log (debug)
//   pxnet-so-radmin.txt  só fala com endereços 26.x.x.x (simula um jogador em outra cidade)
void open_log() {
    InitializeCriticalSection(&g_cs);
    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_t0);
    g_only_radmin = game_file_exists("pxnet-so-radmin.txt");
    if (!game_file_exists("pxnet-log.txt")) return;
    char logpath[MAX_PATH];
    game_file("pxnet.log", logpath);
    g_log = _fsopen(logpath, "w", _SH_DENYWR);
    SYSTEMTIME st;
    GetLocalTime(&st);
    logf("pxnet %s: log de rede do PickUp Express, %04d-%02d-%02d %02d:%02d:%02d", PXNET_VERSION, st.wYear,
         st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    logf("DLL carregada; o resto aparece quando o jogo usar a rede (menu multiplayer)");
    logf("modo só Radmin: %s", g_only_radmin ? "LIGADO (só endereços 26.x.x.x)" : "desligado");
}

void init() {
    char path[MAX_PATH];
    GetSystemDirectoryA(path, MAX_PATH);  // num processo 32 bits isso cai no SysWOW64
    strcat_s(path, "\\wsock32.dll");
    g_real = LoadLibraryA(path);
    logf("wsock32 real: %s (%s)", path, g_real ? "carregado" : "FALHOU");
    g_ready = true;
    if (g_log) log_adapters();
}

}  // namespace

extern "C" {

int WSAAPI x_WSAStartup(WORD ver, LPWSADATA data) {
    int r = real<decltype(&x_WSAStartup)>("WSAStartup")(ver, data);
    logf("WSAStartup(%d.%d) = %d", LOBYTE(ver), HIBYTE(ver), r);
    return r;
}

SOCKET WSAAPI x_socket(int af, int type, int proto) {
    SOCKET s = real<decltype(&x_socket)>("socket")(af, type, proto);
    logf("socket(af=%d, %s, proto=%d) = %u%s", af, type == SOCK_DGRAM ? "UDP" : type == SOCK_STREAM ? "TCP" : "?",
         proto, (unsigned)s, s == INVALID_SOCKET ? " ERRO" : "");
    return s;
}

int WSAAPI x_bind(SOCKET s, const sockaddr* name, int len) {
    int r = real<decltype(&x_bind)>("bind")(s, name, len);
    char a[64];
    addr_str(name, len, a, sizeof a);
    int err = r ? WSAGetLastError() : 0;
    if (r) logf("bind(%u, %s) FALHOU erro=%d", (unsigned)s, a, err);
    else logf("bind(%u, %s) ok", (unsigned)s, a);
    if (r) WSASetLastError(err);
    return r;
}

int WSAAPI x_closesocket(SOCKET s) {
    int r = real<decltype(&x_closesocket)>("closesocket")(s);
    logf("closesocket(%u) = %d", (unsigned)s, r);
    return r;
}

int WSAAPI x_setsockopt(SOCKET s, int level, int opt, const char* val, int len) {
    int r = real<decltype(&x_setsockopt)>("setsockopt")(s, level, opt, val, len);
    int v = (val && len >= 4) ? *reinterpret_cast<const int*>(val) : (val && len >= 1 ? (unsigned char)*val : -1);
    logf("setsockopt(%u, level=0x%x, %s/0x%x, valor=%d) = %d", (unsigned)s, level, optname(level, opt), opt, v, r);
    return r;
}

int WSAAPI x_getsockopt(SOCKET s, int level, int opt, char* val, int* len) {
    return real<decltype(&x_getsockopt)>("getsockopt")(s, level, opt, val, len);
}

int WSAAPI x_recv(SOCKET s, char* buf, int len, int flags) {
    int r = real<decltype(&x_recv)>("recv")(s, buf, len, flags);
    if (r > 0) logf("recv(%u) %d bytes", (unsigned)s, r);
    return r;
}

int WSAAPI x_sendto(SOCKET s, const char* buf, int len, int flags, const sockaddr* to, int tolen) {
    if (!allowed(to)) {  // modo só Radmin: finge que mandou
        char a[64];
        addr_str(to, tolen, a, sizeof a);
        logf("sendto(%u) -> %-21s %4d bytes DESCARTADO (só Radmin)", (unsigned)s, a, len);
        return len;
    }
    int r = real<decltype(&x_sendto)>("sendto")(s, buf, len, flags, to, tolen);
    if (!g_log) return r;
    int err = r < 0 ? WSAGetLastError() : 0;
    char a[64], d[256];
    addr_str(to, tolen, a, sizeof a);
    dump(buf, len, d, sizeof d);
    if (r < 0) logf("sendto(%u) -> %-21s %4d bytes FALHOU erro=%d  %s", (unsigned)s, a, len, err, d);
    else logf("sendto(%u) -> %-21s %4d bytes  %s", (unsigned)s, a, len, d);
    if (r < 0) WSASetLastError(err);
    return r;
}

int WSAAPI x_recvfrom(SOCKET s, char* buf, int len, int flags, sockaddr* from, int* fromlen) {
    sockaddr_in local{};
    int local_len = sizeof local;
    sockaddr* src = from ? from : reinterpret_cast<sockaddr*>(&local);
    int* srclen = from ? fromlen : &local_len;
    int orig_len = srclen ? *srclen : 0;
    int r;
    for (;;) {
        r = real<decltype(&x_recvfrom)>("recvfrom")(s, buf, len, flags, src, srclen);
        if (r < 0 || allowed(src)) break;
        char a[64];  // modo só Radmin: joga fora o pacote da rede local e lê o próximo
        addr_str(src, srclen ? *srclen : 0, a, sizeof a);
        logf("recvfrom(%u) <- %-21s %4d bytes DESCARTADO (só Radmin)", (unsigned)s, a, r);
        if (srclen) *srclen = orig_len;
    }
    int err = r < 0 ? WSAGetLastError() : 0;
    if (r >= 0 && g_log) {
        char a[64], d[256];
        addr_str(src, srclen ? *srclen : 0, a, sizeof a);
        dump(buf, r, d, sizeof d);
        logf("recvfrom(%u) <- %-21s %4d bytes  %s", (unsigned)s, a, r, d);
    } else if (err != WSAEWOULDBLOCK) {
        logf("recvfrom(%u) erro=%d", (unsigned)s, err);
    }
    InterlockedIncrement(&g_recv_count);
    if (r < 0) WSASetLastError(err);
    return r;
}

hostent* WSAAPI x_gethostbyname(const char* name) {
    hostent* he = real<decltype(&x_gethostbyname)>("gethostbyname")(name);
    char ips[256] = {};
    size_t pos = 0;
    for (int i = 0; he && he->h_addr_list[i] && pos + 20 < sizeof ips; ++i) {
        const unsigned char* b = reinterpret_cast<const unsigned char*>(he->h_addr_list[i]);
        pos += snprintf(ips + pos, sizeof ips - pos, "%s%u.%u.%u.%u", i ? ", " : "", b[0], b[1], b[2], b[3]);
    }
    logf("gethostbyname(\"%s\") = %s", name ? name : "(null)", he ? ips : "FALHOU");
    return he;
}

// Correção: o jogo acha o servidor por IP, pergunta o nome desse IP (gethostbyaddr) e depois resolve o nome
// de volta (gethostbyname). Com o Radmin o nome volta com vários IPs e o primeiro pode ser o da rede local
// do host, inalcançável para quem está em outra cidade. Aqui o "nome" de um IP é o próprio IP em texto,
// e o gethostbyname("26.x.x.x") devolve exatamente esse IP.
hostent* WSAAPI x_gethostbyaddr(const char* addr, int len, int type) {
    if (addr && len == 4 && type == AF_INET) {
        thread_local char name[16];
        thread_local char ip[4];
        thread_local char* addrs[2];
        thread_local char* aliases[1];
        thread_local hostent he;
        const unsigned char* b = reinterpret_cast<const unsigned char*>(addr);
        snprintf(name, sizeof name, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
        memcpy(ip, addr, 4);
        addrs[0] = ip;
        addrs[1] = nullptr;
        aliases[0] = nullptr;
        he.h_name = name;
        he.h_aliases = aliases;
        he.h_addrtype = AF_INET;
        he.h_length = 4;
        he.h_addr_list = addrs;
        logf("gethostbyaddr(%s) = \"%s\" (corrigido: nome = o próprio IP)", name, name);
        return &he;
    }
    return real<decltype(&x_gethostbyaddr)>("gethostbyaddr")(addr, len, type);
}

unsigned long WSAAPI x_inet_addr(const char* cp) {
    unsigned long r = real<decltype(&x_inet_addr)>("inet_addr")(cp);
    logf("inet_addr(\"%s\")", cp ? cp : "(null)");
    return r;
}

char* WSAAPI x_inet_ntoa(in_addr in) {
    return real<decltype(&x_inet_ntoa)>("inet_ntoa")(in);
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) open_log();
    if (reason == DLL_PROCESS_DETACH && g_log) {
        logf("fim (recvfrom chamado %ld vezes)", g_recv_count);
        fclose(g_log);
        g_log = nullptr;
    }
    return TRUE;
}

}  // extern "C"
