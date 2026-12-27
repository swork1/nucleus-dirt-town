#include <windows.h>
#include <winioctl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef FSCTL_SET_REPARSE_POINT
#define FSCTL_SET_REPARSE_POINT 0x000900A4
#endif
#ifndef IO_REPARSE_TAG_MOUNT_POINT
#define IO_REPARSE_TAG_MOUNT_POINT 0xA0000003L
#endif

typedef struct {
    DWORD ReparseTag;
    WORD  ReparseDataLength;
    WORD  Reserved;
    WORD  SubstituteNameOffset;
    WORD  SubstituteNameLength;
    WORD  PrintNameOffset;
    WORD  PrintNameLength;
    WCHAR PathBuffer[1];
} ShimReparseDataBuffer_t;

typedef bool (__cdecl *fn_SteamAPI_Init)(void);
typedef void* (__cdecl *fn_SteamUGC)(void);
typedef bool (__cdecl *fn_SetGlobalStatusCB)(void*, void*);
typedef bool (__cdecl *fn_GetNextCallback)(int, void*);
typedef void (__cdecl *fn_SockRunCallbacks)(void*);
typedef void (__cdecl *fn_StatusChangedCB)(void*);
typedef int (__cdecl *fn_GetRTStatus)(void*, uint32_t, void*, int, void*);
typedef void* (__cdecl *fn_NetworkingUtils)(void);
typedef void* (__cdecl *fn_AllocateMessage)(void*, int);
typedef void (__cdecl *fn_SendMessages)(void*, int, void* const*, int64_t*);
typedef int (__cdecl *fn_RecvMessages)(void*, uint32_t, void**, int);
typedef void (__cdecl *fn_ReleaseMessage)(void*);

#pragma pack(push, 8)
typedef struct {
    int32_t m_hSteamUser;
    int32_t m_iCallback;
    uint8_t *m_pubParam;
    int32_t m_cubParam;
} ShimCallbackMsg_t;

typedef struct {
    void *m_pData;
    int32_t m_cbSize;
    uint32_t m_conn;
    uint8_t m_identityPeer[136];
    int64_t m_nConnUserData;
    int64_t m_usecTimeReceived;
    int64_t m_nMessageNumber;
    void *m_pfnFreeData;
    void *m_pfnRelease;
    int32_t m_nChannel;
    int32_t m_nFlags;
    int64_t m_nUserData;
    uint16_t m_idxLane;
    uint16_t _pad[3];
} ShimNetworkingMessage_t;

typedef struct {
    int32_t m_eState;
    int32_t m_nPing;
    float m_flConnectionQualityLocal;
    float m_flConnectionQualityRemote;
    float m_flOutPacketsPerSec;
    float m_flOutBytesPerSec;
    float m_flInPacketsPerSec;
    float m_flInBytesPerSec;
    int32_t m_nSendRateBytesPerSecond;
    int32_t m_cbPendingUnreliable;
    int32_t m_cbPendingReliable;
    int32_t m_cbSentUnackedReliable;
    int64_t m_usecQueueTime;
    uint32_t reserved[16];
} ShimRTStatus_t;

typedef struct {
    int32_t m_cbPendingUnreliable;
    int32_t m_cbPendingReliable;
    int32_t m_cbSentUnackedReliable;
    int32_t _reservePad1;
    int64_t m_usecQueueTime;
    uint32_t reserved[10];
} ShimRTLaneStatus_t;
#pragma pack(pop)

_Static_assert(offsetof(ShimNetworkingMessage_t, m_idxLane) == 0xD0, "m_idxLane offset mismatch");
_Static_assert(offsetof(ShimRTStatus_t, m_nSendRateBytesPerSecond) == 0x20, "m_nSendRateBytesPerSecond offset mismatch");
_Static_assert(sizeof(ShimRTLaneStatus_t) == 0x40, "ShimRTLaneStatus_t size mismatch");

#define STEAM_CB_NET_STATUS_CHANGED 1221
#define STATUS_QUEUE_CAP 64
#define STATUS_PAYLOAD_MAX 1024
#define LANE_MAGIC_0 0xD7
#define LANE_MAGIC_1 0x1A

static CRITICAL_SECTION g_cs;
static INIT_ONCE g_cs_once = INIT_ONCE_STATIC_INIT;
static fn_StatusChangedCB g_status_cb = NULL;
static uint8_t g_status_queue[STATUS_QUEUE_CAP][STATUS_PAYLOAD_MAX];
static int g_q_head = 0;
static int g_q_tail = 0;
static int g_q_count = 0;

static BOOL CALLBACK init_cs_once(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx;
    InitializeCriticalSection(&g_cs);
    return TRUE;
}

static CRITICAL_SECTION* get_lock(void) {
    InitOnceExecuteOnce(&g_cs_once, init_cs_once, NULL, NULL);
    return &g_cs;
}

static HMODULE get_goldberg(void) {
    static HMODULE h = NULL;
    if (!h) {
        h = GetModuleHandleA("goldberg_api64.dll");
        if (!h) {
            char buf[MAX_PATH];
            HMODULE self = NULL;
            GetModuleHandleExA(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                (LPCSTR)&get_goldberg,
                &self
            );
            DWORD n = GetModuleFileNameA(self, buf, MAX_PATH);
            while (n > 0 && buf[n - 1] != '\\' && buf[n - 1] != '/') {
                n--;
            }
            if (n > 0 && n + 18 < MAX_PATH) {
                lstrcpyA(buf + n, "goldberg_api64.dll");
                h = LoadLibraryA(buf);
            }
            if (!h) {
                h = LoadLibraryA("goldberg_api64.dll");
            }
        }
    }
    return h;
}

static bool is_dir_empty_w(const WCHAR *dirPath) {
    WCHAR pat[1024];
    if (_snwprintf(pat, 1024, L"%ls\\*", dirPath) < 0) return false;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool empty = true;
    do {
        if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
            empty = false;
            break;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return empty;
}

static bool set_directory_junction_w(const WCHAR *linkDir, const WCHAR *targetDir) {
    size_t tgtLen = wcslen(targetDir);
    if (tgtLen == 0 || tgtLen + 8 > 1024) return false;

    WCHAR subName[1032];
    _snwprintf(subName, 1032, L"\\??\\%ls", targetDir);
    WORD subBytes = (WORD)(wcslen(subName) * sizeof(WCHAR));
    WORD printBytes = (WORD)(tgtLen * sizeof(WCHAR));
    WORD dataLen = (WORD)(8 + subBytes + sizeof(WCHAR) + printBytes + sizeof(WCHAR));
    DWORD totalSize = 8 + (DWORD)dataLen;

    ShimReparseDataBuffer_t *rdb = (ShimReparseDataBuffer_t*)calloc(1, totalSize);
    if (!rdb) return false;
    rdb->ReparseTag = IO_REPARSE_TAG_MOUNT_POINT;
    rdb->ReparseDataLength = dataLen;
    rdb->Reserved = 0;
    rdb->SubstituteNameOffset = 0;
    rdb->SubstituteNameLength = subBytes;
    rdb->PrintNameOffset = (WORD)(subBytes + sizeof(WCHAR));
    rdb->PrintNameLength = printBytes;
    memcpy(rdb->PathBuffer, subName, subBytes);
    memcpy((uint8_t*)rdb->PathBuffer + rdb->PrintNameOffset, targetDir, printBytes);

    HANDLE hDir = CreateFileW(
        linkDir,
        GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS,
        NULL
    );
    if (hDir == INVALID_HANDLE_VALUE) {
        free(rdb);
        return false;
    }

    DWORD bytesRet = 0;
    BOOL ok = DeviceIoControl(hDir, FSCTL_SET_REPARSE_POINT, rdb, totalSize, NULL, 0, &bytesRet, NULL);
    CloseHandle(hDir);
    free(rdb);
    return ok ? true : false;
}

/* If Dirt Town.js wrote .junction_target.txt inside Player 1's Nucleus Dirt Town account dir,
 * link player/saves/sites/workshop/backup directly to the real Steam Dirt Town account dir. */
static void ensure_save_junctions(void) {
    WCHAR appData[1024];
    DWORD nApp = GetEnvironmentVariableW(L"APPDATA", appData, 1024);
    if (nApp == 0 || nApp >= 1024) return;

    WCHAR sidPath[1024];
    if (_snwprintf(sidPath, 1024, L"%ls\\Goldberg SteamEmu Saves\\settings\\user_steam_id.txt", appData) < 0) return;
    HANDLE hSid = CreateFileW(sidPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hSid == INVALID_HANDLE_VALUE) return;
    char sidBuf[64];
    DWORD br = 0;
    BOOL rok = ReadFile(hSid, sidBuf, sizeof(sidBuf) - 1, &br, NULL);
    CloseHandle(hSid);
    if (!rok || br == 0) return;
    sidBuf[br] = '\0';
    uint64_t steamId = _strtoui64(sidBuf, NULL, 10);
    if (steamId <= 76561197960265728ULL) return;
    uint64_t acctId = steamId - 76561197960265728ULL;

    WCHAR nucHome[1024];
    if (_snwprintf(nucHome, 1024, L"%ls\\Dirt Town\\%llu", appData, (unsigned long long)acctId) < 0) return;

    WCHAR markerPath[1024];
    if (_snwprintf(markerPath, 1024, L"%ls\\.junction_target.txt", nucHome) < 0) return;
    HANDLE hMark = CreateFileW(markerPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hMark == INVALID_HANDLE_VALUE) return;
    char utf8Target[2048];
    br = 0;
    rok = ReadFile(hMark, utf8Target, sizeof(utf8Target) - 1, &br, NULL);
    CloseHandle(hMark);
    if (!rok || br == 0) return;
    utf8Target[br] = '\0';

    /* Strip optional UTF-8 BOM and trailing whitespace/slashes */
    char *p = utf8Target;
    if ((uint8_t)p[0] == 0xEF && (uint8_t)p[1] == 0xBB && (uint8_t)p[2] == 0xBF) p += 3;
    size_t plen = strlen(p);
    while (plen > 0 && (p[plen - 1] == '\r' || p[plen - 1] == '\n' || p[plen - 1] == ' ' || p[plen - 1] == '\\' || p[plen - 1] == '/')) {
        p[--plen] = '\0';
    }
    if (plen == 0) return;

    WCHAR realHome[1024];
    int wn = MultiByteToWideChar(CP_UTF8, 0, p, -1, realHome, 1024);
    if (wn <= 0 || wn >= 1024) return;

    /* Normalize slashes and collapse any accidental double-backslashes (e.g. "C:\...\NucleusCoop\\AppData")
     * since NTFS reparse point SubstituteName targets reject embedded empty path segments. */
    {
        size_t r = 0, w = 0;
        while (realHome[r] != L'\0') {
            WCHAR ch = (realHome[r] == L'/') ? L'\\' : realHome[r];
            if (ch == L'\\' && w > 1 && realHome[w - 1] == L'\\') {
                r++;
                continue;
            }
            realHome[w++] = ch;
            r++;
        }
        while (w > 0 && realHome[w - 1] == L'\\') w--;
        realHome[w] = L'\0';
        if (w == 0) return;
    }

    static const WCHAR *subs[5] = { L"player", L"saves", L"sites", L"workshop", L"backup" };
    for (int i = 0; i < 5; i++) {
        WCHAR realSub[1024], nucSub[1024];
        if (_snwprintf(realSub, 1024, L"%ls\\%ls", realHome, subs[i]) < 0) continue;
        if (_snwprintf(nucSub, 1024, L"%ls\\%ls", nucHome, subs[i]) < 0) continue;

        CreateDirectoryW(realSub, NULL);
        DWORD attrs = GetFileAttributesW(nucSub);
        if (attrs != INVALID_FILE_ATTRIBUTES) {
            if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
                if (!set_directory_junction_w(nucSub, realSub)) {
                    if (RemoveDirectoryW(nucSub) && CreateDirectoryW(nucSub, NULL)) {
                        if (!set_directory_junction_w(nucSub, realSub)) RemoveDirectoryW(nucSub);
                    }
                }
                continue;
            }
            if ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0 && is_dir_empty_w(nucSub)) {
                set_directory_junction_w(nucSub, realSub);
            }
            continue;
        }
        if (CreateDirectoryW(nucSub, NULL)) {
            if (!set_directory_junction_w(nucSub, realSub)) {
                RemoveDirectoryW(nucSub);
            }
        }
    }
}

__declspec(dllexport) int __cdecl SteamInternal_SteamAPI_Init(const char *pszInternalCheckInterfaceVersions, char *pOutErrMsg) {
    (void)pszInternalCheckInterfaceVersions;
    ensure_save_junctions();
    HMODULE h = get_goldberg();
    if (!h) {
        if (pOutErrMsg) lstrcpynA(pOutErrMsg, "Failed to load goldberg_api64.dll", 1024);
        return 1;
    }
    fn_SteamAPI_Init pInit = (fn_SteamAPI_Init)(void*)GetProcAddress(h, "SteamAPI_Init");
    if (!pInit) {
        if (pOutErrMsg) lstrcpynA(pOutErrMsg, "SteamAPI_Init not found in goldberg_api64.dll", 1024);
        return 1;
    }
    if (pInit()) {
        if (pOutErrMsg) pOutErrMsg[0] = '\0';
        return 0;
    }
    if (pOutErrMsg) lstrcpynA(pOutErrMsg, "SteamAPI_Init returned false", 1024);
    return 1;
}

__declspec(dllexport) void* __cdecl SteamAPI_SteamUGC_v018(void) {
    HMODULE h = get_goldberg();
    if (!h) return NULL;
    fn_SteamUGC pUgc = (fn_SteamUGC)(void*)GetProcAddress(h, "SteamAPI_SteamUGC_v017");
    if (!pUgc) pUgc = (fn_SteamUGC)(void*)GetProcAddress(h, "SteamUGC");
    return pUgc ? pUgc() : NULL;
}

__declspec(dllexport) bool __cdecl SteamAPI_ISteamNetworkingUtils_SetGlobalCallback_SteamNetConnectionStatusChanged(void *self, void *fnCallback) {
    EnterCriticalSection(get_lock());
    g_status_cb = (fn_StatusChangedCB)fnCallback;
    LeaveCriticalSection(get_lock());

    HMODULE h = get_goldberg();
    if (!h) return false;
    fn_SetGlobalStatusCB pFn = (fn_SetGlobalStatusCB)(void*)GetProcAddress(
        h, "SteamAPI_ISteamNetworkingUtils_SetGlobalCallback_SteamNetConnectionStatusChanged");
    return pFn ? pFn(self, fnCallback) : true;
}

__declspec(dllexport) bool __cdecl SteamAPI_ManualDispatch_GetNextCallback(int hSteamPipe, ShimCallbackMsg_t *pCallbackMsg) {
    HMODULE h = get_goldberg();
    if (!h) return false;
    fn_GetNextCallback pNext = (fn_GetNextCallback)(void*)GetProcAddress(h, "SteamAPI_ManualDispatch_GetNextCallback");
    if (!pNext) return false;

    bool ok = pNext(hSteamPipe, pCallbackMsg);
    if (ok && pCallbackMsg && pCallbackMsg->m_iCallback == STEAM_CB_NET_STATUS_CHANGED &&
        pCallbackMsg->m_pubParam && pCallbackMsg->m_cubParam > 0 && pCallbackMsg->m_cubParam <= STATUS_PAYLOAD_MAX) {
        EnterCriticalSection(get_lock());
        if (g_q_count < STATUS_QUEUE_CAP) {
            memcpy(g_status_queue[g_q_tail], pCallbackMsg->m_pubParam, (size_t)pCallbackMsg->m_cubParam);
            g_q_tail = (g_q_tail + 1) % STATUS_QUEUE_CAP;
            g_q_count++;
        }
        LeaveCriticalSection(get_lock());
    }
    return ok;
}

__declspec(dllexport) void __cdecl SteamAPI_ISteamNetworkingSockets_RunCallbacks(void *self) {
    HMODULE h = get_goldberg();
    if (h) {
        fn_SockRunCallbacks pRun = (fn_SockRunCallbacks)(void*)GetProcAddress(h, "SteamAPI_ISteamNetworkingSockets_RunCallbacks");
        if (pRun) pRun(self);
    }

    for (;;) {
        uint8_t item[STATUS_PAYLOAD_MAX];
        fn_StatusChangedCB cb = NULL;
        int has_item = 0;

        EnterCriticalSection(get_lock());
        cb = g_status_cb;
        if (cb && g_q_count > 0) {
            memcpy(item, g_status_queue[g_q_head], STATUS_PAYLOAD_MAX);
            g_q_head = (g_q_head + 1) % STATUS_QUEUE_CAP;
            g_q_count--;
            has_item = 1;
        }
        LeaveCriticalSection(get_lock());

        if (!has_item) break;
        cb(item);
    }
}

__declspec(dllexport) int __cdecl SteamAPI_ISteamNetworkingSockets_GetConnectionRealTimeStatus(
    void *self, uint32_t hConn, ShimRTStatus_t *pStatus, int nLanes, ShimRTLaneStatus_t *pLanes) {
    // Zero-init before Goldberg writes partial fields so stack garbage does not trigger flow-control stalls.
    if (pStatus) {
        memset(pStatus, 0, sizeof(ShimRTStatus_t));
    }
    if (pLanes && nLanes > 0) {
        memset(pLanes, 0, (size_t)nLanes * sizeof(ShimRTLaneStatus_t));
    }

    HMODULE h = get_goldberg();
    if (!h) return 15; // k_EResultFail
    fn_GetRTStatus pRT = (fn_GetRTStatus)(void*)GetProcAddress(
        h, "SteamAPI_ISteamNetworkingSockets_GetConnectionRealTimeStatus");
    if (!pRT) return 1;

    int rc = pRT(self, hConn, pStatus, nLanes, pLanes);
    if (pStatus) {
        if (pStatus->m_nSendRateBytesPerSecond <= 0) {
            pStatus->m_nSendRateBytesPerSecond = 10 * 1024 * 1024;
        }
        if (pStatus->m_cbPendingUnreliable < 0) pStatus->m_cbPendingUnreliable = 0;
        if (pStatus->m_cbPendingReliable < 0) pStatus->m_cbPendingReliable = 0;
        if (pStatus->m_cbSentUnackedReliable < 0) pStatus->m_cbSentUnackedReliable = 0;
        if (pStatus->m_usecQueueTime < 0) pStatus->m_usecQueueTime = 0;
    }
    if (pLanes && nLanes > 0) {
        for (int i = 0; i < nLanes; i++) {
            if (pLanes[i].m_cbPendingUnreliable < 0) pLanes[i].m_cbPendingUnreliable = 0;
            if (pLanes[i].m_cbPendingReliable < 0) pLanes[i].m_cbPendingReliable = 0;
            if (pLanes[i].m_cbSentUnackedReliable < 0) pLanes[i].m_cbSentUnackedReliable = 0;
            if (pLanes[i].m_usecQueueTime < 0) pLanes[i].m_usecQueueTime = 0;
        }
    }
    return rc;
}

__declspec(dllexport) void __cdecl SteamAPI_ISteamNetworkingSockets_SendMessages(
    void *self, int nMessages, ShimNetworkingMessage_t * const *pMessages, int64_t *pOutMessageNumberOrResult) {
    HMODULE h = get_goldberg();
    if (!h) return;
    fn_SendMessages pSends = (fn_SendMessages)(void*)GetProcAddress(h, "SteamAPI_ISteamNetworkingSockets_SendMessages");
    fn_NetworkingUtils pNU = (fn_NetworkingUtils)(void*)GetProcAddress(h, "SteamAPI_SteamNetworkingUtils_SteamAPI_v004");
    fn_AllocateMessage pAlloc = (fn_AllocateMessage)(void*)GetProcAddress(h, "SteamAPI_ISteamNetworkingUtils_AllocateMessage");
    fn_ReleaseMessage pRel = (fn_ReleaseMessage)(void*)GetProcAddress(h, "SteamAPI_SteamNetworkingMessage_t_Release");
    if (!pSends) return;

    if (nMessages <= 0 || !pMessages || !pNU || !pAlloc || !pRel) {
        pSends(self, nMessages, (void* const*)pMessages, pOutMessageNumberOrResult);
        return;
    }

    void *nu = pNU();
    if (!nu) {
        pSends(self, nMessages, (void* const*)pMessages, pOutMessageNumberOrResult);
        return;
    }

    ShimNetworkingMessage_t **wrapped = (ShimNetworkingMessage_t**)malloc((size_t)nMessages * sizeof(ShimNetworkingMessage_t*));
    if (!wrapped) {
        pSends(self, nMessages, (void* const*)pMessages, pOutMessageNumberOrResult);
        return;
    }

    int alloc_ok = 1;
    for (int i = 0; i < nMessages; i++) {
        wrapped[i] = NULL;
        ShimNetworkingMessage_t *orig = pMessages[i];
        if (!orig || orig->m_cbSize < 0) {
            alloc_ok = 0;
            break;
        }
        int sz = orig->m_cbSize;
        ShimNetworkingMessage_t *nw = (ShimNetworkingMessage_t*)pAlloc(nu, sz + 4);
        if (!nw || !nw->m_pData) {
            if (nw) pRel(nw);
            alloc_ok = 0;
            break;
        }
        if (sz > 0 && orig->m_pData) {
            memcpy(nw->m_pData, orig->m_pData, (size_t)sz);
        }
        uint8_t *tag = (uint8_t*)nw->m_pData + sz;
        tag[0] = LANE_MAGIC_0;
        tag[1] = LANE_MAGIC_1;
        tag[2] = (uint8_t)(orig->m_idxLane & 0xFF);
        tag[3] = (uint8_t)((orig->m_idxLane >> 8) & 0xFF);
        nw->m_conn = orig->m_conn;
        memcpy(nw->m_identityPeer, orig->m_identityPeer, sizeof(nw->m_identityPeer));
        nw->m_nConnUserData = orig->m_nConnUserData;
        nw->m_nChannel = orig->m_nChannel;
        nw->m_nFlags = orig->m_nFlags;
        nw->m_nUserData = orig->m_nUserData;
        nw->m_idxLane = 0;
        wrapped[i] = nw;
    }

    if (!alloc_ok) {
        for (int i = 0; i < nMessages; i++) {
            if (wrapped[i]) pRel(wrapped[i]);
        }
        free(wrapped);
        pSends(self, nMessages, (void* const*)pMessages, pOutMessageNumberOrResult);
        return;
    }

    for (int i = 0; i < nMessages; i++) {
        pRel(pMessages[i]);
    }
    pSends(self, nMessages, (void* const*)wrapped, pOutMessageNumberOrResult);
    free(wrapped);
}

__declspec(dllexport) int __cdecl SteamAPI_ISteamNetworkingSockets_ReceiveMessagesOnConnection(
    void *self, uint32_t hConn, ShimNetworkingMessage_t **ppOutMessages, int nMaxMessages) {
    HMODULE h = get_goldberg();
    if (!h) return 0;
    fn_RecvMessages pRecv = (fn_RecvMessages)(void*)GetProcAddress(
        h, "SteamAPI_ISteamNetworkingSockets_ReceiveMessagesOnConnection");
    if (!pRecv) return 0;

    int n = pRecv(self, hConn, (void**)ppOutMessages, nMaxMessages);
    if (n > 0 && ppOutMessages) {
        for (int i = 0; i < n; i++) {
            ShimNetworkingMessage_t *rm = ppOutMessages[i];
            if (rm && rm->m_pData && rm->m_cbSize >= 4) {
                uint8_t *tag = (uint8_t*)rm->m_pData + (rm->m_cbSize - 4);
                if (tag[0] == LANE_MAGIC_0 && tag[1] == LANE_MAGIC_1) {
                    rm->m_idxLane = (uint16_t)(tag[2] | ((uint16_t)tag[3] << 8));
                    rm->m_cbSize -= 4;
                }
            }
        }
    }
    return n;
}

/* ---- Raw mouse input for multiple keyboards/mice ----
 *
 * While the game captures the mouse (looking around, driving), SDL3 ignores WM_MOUSEMOVE/WM_xBUTTON and reads the
 * mouse only through GetRawInputBuffer() on its own thread. ProtoInput gives each instance its own mouse by posting
 * WM_INPUT messages that only its GetRawInputData() hook can decode; it doesn't cover GetRawInputBuffer(). The two
 * hooks below hand those posted messages to SDL. Without ProtoInput redirection they behave like the originals. */
#define PROTO_RAWINPUT_TAG 0xAB000000u
#define ALIGN8(n) (((n) + 7u) & ~7u)

static bool rawinput_message_pending(void) {
    MSG msg;
    return PeekMessageW(&msg, NULL, WM_INPUT, WM_INPUT, PM_NOREMOVE) && msg.message == WM_INPUT;
}

static UINT WINAPI hook_GetRawInputBuffer(PRAWINPUT pData, PUINT pcbSize, UINT cbSizeHeader) {
    if (!pcbSize || cbSizeHeader != sizeof(RAWINPUTHEADER)) return GetRawInputBuffer(pData, pcbSize, cbSizeHeader);

    const UINT capacity = *pcbSize;
    UINT n = GetRawInputBuffer(pData, pcbSize, cbSizeHeader);
    if (n != 0) return n;
    if (!pData) {
        if (*pcbSize < sizeof(RAWINPUT) && rawinput_message_pending()) *pcbSize = sizeof(RAWINPUT);
        return 0;
    }

    UINT used = 0;
    while (rawinput_message_pending()) {
        if (capacity - used < sizeof(RAWINPUT)) {
            if (n > 0) break;
            *pcbSize = sizeof(RAWINPUT);
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return (UINT)-1;
        }
        MSG msg;
        if (!PeekMessageW(&msg, NULL, WM_INPUT, WM_INPUT, PM_REMOVE) || msg.message != WM_INPUT) break;

        RAWINPUT ri;
        UINT size = sizeof(ri);
        const UINT got = GetRawInputData((HRAWINPUT)msg.lParam, RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER));
        if (((UINT)msg.lParam & 0xFF000000u) != PROTO_RAWINPUT_TAG) {
            DefWindowProcW(msg.hwnd, msg.message, msg.wParam, msg.lParam); /* lets Windows free a real packet */
        }
        if (got == (UINT)-1 || got == 0) continue;
        if (ri.header.dwType != RIM_TYPEMOUSE && ri.header.dwType != RIM_TYPEKEYBOARD) continue;

        ri.header.dwSize = sizeof(RAWINPUT); /* the caller steps through the buffer by dwSize */
        memcpy((uint8_t*)pData + used, &ri, sizeof(ri));
        used += ALIGN8((UINT)sizeof(ri));
        n++;
    }
    return n;
}

static DWORD WINAPI hook_MsgWaitForMultipleObjects(DWORD nCount, const HANDLE *pHandles, BOOL fWaitAll,
                                                   DWORD dwMilliseconds, DWORD dwWakeMask) {
    if (dwWakeMask == QS_RAWINPUT && !fWaitAll) {
        /* Posted WM_INPUT counts as QS_POSTMESSAGE, and doesn't wake the wait again once it has been peeked at. */
        if (rawinput_message_pending()) return WAIT_OBJECT_0 + nCount;
        dwWakeMask |= QS_POSTMESSAGE;
    }
    return MsgWaitForMultipleObjects(nCount, pHandles, fWaitAll, dwMilliseconds, dwWakeMask);
}

/* ---- Arrow keys for multiple keyboards/mice ----
 *
 * Nucleus' ProtoInput posts each player's key presses as WM_KEYDOWN/WM_KEYUP without the extended-key flag. SDL tells
 * keys apart by scan code, so it takes the arrow keys, Home, Delete, etc. for their numpad twins. Put the flag back. */
static bool is_extended_key(WPARAM vk) {
    switch (vk) {
        case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT:
        case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT: case VK_INSERT: case VK_DELETE:
        case VK_DIVIDE: case VK_LWIN: case VK_RWIN: case VK_APPS:
            return true;
        default:
            return false;
    }
}

/* Only ProtoInput's GetRawInputData() hook accepts its made-up handles. Without it, key messages come from Windows and
 * are already right (the numpad sends the same keys without the flag while Num Lock is off). */
static bool input_is_redirected(void) {
    UINT size = 0;
    return GetRawInputData((HRAWINPUT)(ULONG_PTR)PROTO_RAWINPUT_TAG, RID_INPUT, NULL, &size,
                           sizeof(RAWINPUTHEADER)) != (UINT)-1;
}

static LRESULT WINAPI hook_DispatchMessageW(const MSG *msg) {
    if (msg && (msg->message == WM_KEYDOWN || msg->message == WM_KEYUP) && !(HIWORD(msg->lParam) & KF_EXTENDED) &&
        is_extended_key(msg->wParam) && input_is_redirected()) {
        MSG fixed = *msg;
        fixed.lParam |= (LPARAM)KF_EXTENDED << 16;
        return DispatchMessageW(&fixed);
    }
    return DispatchMessageW(msg);
}

/* Points the game's own import of a user32 function at a replacement. */
static void patch_game_import(const char *name, void *replacement) {
    uint8_t *base = (uint8_t*)GetModuleHandleW(NULL);
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS*)(base + ((const IMAGE_DOS_HEADER*)base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir.VirtualAddress == 0) return;

    const IMAGE_IMPORT_DESCRIPTOR *imp = (const IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress);
    for (; imp->Name; imp++) {
        if (lstrcmpiA((const char*)(base + imp->Name), "user32.dll") != 0 || !imp->OriginalFirstThunk) continue;
        const IMAGE_THUNK_DATA *names = (const IMAGE_THUNK_DATA*)(base + imp->OriginalFirstThunk);
        IMAGE_THUNK_DATA *slots = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            const IMAGE_IMPORT_BY_NAME *entry = (const IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            if (strcmp((const char*)entry->Name, name) != 0) continue;
            DWORD old;
            if (VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), PAGE_READWRITE, &old)) {
                slots->u1.Function = (ULONG_PTR)replacement;
                VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), old, &old);
            }
            return;
        }
    }
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
        /* Force SDL3 to read gamepads exclusively via XInput so ProtoInput.XinputHook
         * cleanly isolates each split-screen instance's controller and allow unfocused play. */
        SetEnvironmentVariableA("SDL_XINPUT_ENABLED", "1");
        SetEnvironmentVariableA("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS", "1");
        SetEnvironmentVariableA("SDL_JOYSTICK_HIDAPI", "0");
        SetEnvironmentVariableA("SDL_JOYSTICK_RAWINPUT", "0");
        SetEnvironmentVariableA("SDL_JOYSTICK_WGI", "0");
        SetEnvironmentVariableA("SDL_JOYSTICK_DIRECTINPUT", "0");
        SetEnvironmentVariableA("SDL_WINDOWS_GAMEINPUT", "0");
        patch_game_import("GetRawInputBuffer", (void*)hook_GetRawInputBuffer);
        patch_game_import("MsgWaitForMultipleObjects", (void*)hook_MsgWaitForMultipleObjects);
        patch_game_import("DispatchMessageW", (void*)hook_DispatchMessageW);
    }
    return TRUE;
}
