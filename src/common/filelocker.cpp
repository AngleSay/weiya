#include "filelocker.h"

#ifdef _WIN32
#include <windows.h>
#include <restartmanager.h>
#include <QVector>
#endif

namespace dc {

QList<LockProcess> whoLocks(const QString& path)
{
    QList<LockProcess> out;
#ifdef _WIN32
    if (path.isEmpty()) return out;

    DWORD session = 0;
    WCHAR sessionKey[64] = {0};
    if (RmStartSession(&session, 0, sessionKey) != ERROR_SUCCESS) return out;

    const QString native = path;
    LPCWSTR resource = reinterpret_cast<LPCWSTR>(native.utf16());
    const DWORD reg = RmRegisterResources(session, 1, &resource, 0, nullptr, 0, nullptr);
    if (reg != ERROR_SUCCESS) {
        RmEndSession(session);
        return out;
    }

    UINT procInfoNeeded = 0, procInfoCount = 0;
    DWORD reason = 0;
    UINT res = RmGetList(session, &procInfoNeeded, &procInfoCount, nullptr, &reason);
    if (res == ERROR_MORE_DATA) {
        QVector<BYTE> buf(static_cast<int>(procInfoNeeded) * sizeof(RM_PROCESS_INFO));
        auto* info = reinterpret_cast<RM_PROCESS_INFO*>(buf.data());
        procInfoCount = procInfoNeeded;
        res = RmGetList(session, &procInfoNeeded, &procInfoCount, info, &reason);
        if (res == ERROR_SUCCESS) {
            for (DWORD i = 0; i < procInfoCount; ++i) {
                LockProcess lp;
                lp.name = QString::fromWCharArray(info[i].strAppName);
                lp.pid  = info[i].Process.dwProcessId;
                out << lp;
            }
        }
    }
    RmEndSession(session);
#endif
    return out;
}

} // namespace dc
