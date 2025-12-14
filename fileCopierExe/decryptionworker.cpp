#include "decryptionworker.h"
#include <windows.h>
#include <atlbase.h>
#include <algorithm>
#include <vector>

// Qt 头文件
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QTextCodec>
#include <QDebug>

// --- 辅助函数保持不变 ---
QString HResultToString(HRESULT hr) {
    return QString("0x%1").arg((unsigned int)hr, 8, 16, QLatin1Char('0'));
}

HRESULT GetProperty(IDispatch* pDisp, LPCOLESTR propName, CComVariant& result) {
    DISPID dispID;
    LPOLESTR nonConstPropName = const_cast<LPOLESTR>(propName);
    HRESULT hr = pDisp->GetIDsOfNames(IID_NULL, &nonConstPropName, 1, LOCALE_USER_DEFAULT, &dispID);
    if (FAILED(hr)) return hr;
    DISPPARAMS noArgs = { NULL, NULL, 0, 0 };
    return pDisp->Invoke(dispID, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_PROPERTYGET, &noArgs, &result, NULL, NULL);
}

HRESULT CallMethod(IDispatch* pDisp, LPCOLESTR methodName, VARIANT* params, int paramCount, CComVariant& result) {
    DISPID dispID;
    LPOLESTR nonConstMethodName = const_cast<LPOLESTR>(methodName);
    HRESULT hr = pDisp->GetIDsOfNames(IID_NULL, &nonConstMethodName, 1, LOCALE_USER_DEFAULT, &dispID);
    if (FAILED(hr)) return hr;
    DISPPARAMS dispParams = { params, NULL, (UINT)paramCount, 0 };
    if (paramCount > 1) {
        std::reverse(&dispParams.rgvarg[0], &dispParams.rgvarg[paramCount]);
    }
    return pDisp->Invoke(dispID, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &dispParams, &result, NULL, NULL);
}

std::string BstrToStdString(BSTR bstr) {
    if (!bstr) return "";
    int len = SysStringLen(bstr);
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, bstr, len, NULL, 0, NULL, NULL);
    std::string strTo(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, bstr, len, &strTo[0], size_needed, NULL, NULL);
    return strTo;
}
// --- 辅助函数结束 ---

DecryptionWorker::DecryptionWorker(QObject* parent) : QObject(parent) {}

// [新增] 过滤规则
bool DecryptionWorker::isIgnoredDir(const QString& dirName) {
    // 忽略列表：不区分大小写
    static QStringList ignores = {
        ".vs",  ".svn",          // IDE配置
        "debug", "release", "x64", "x86", // 编译输出
        "bin", "obj", "ipch", "build",    // 中间文件
        "packages"                        // NuGet包
    };
    return ignores.contains(dirName, Qt::CaseInsensitive);
}

void DecryptionWorker::processFiles(const QString& sourceDir, const QString& destDir)
{
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) { emit errorOccurred(QString::fromLocal8Bit("错误: 线程内 COM 初始化失败。")); emit finished(); return; }

    // 1. 连接 Visual Studio
    CComPtr<IDispatch> pDTE;
    CLSID clsid;
    std::vector<const wchar_t*> vsVersions = { L"VisualStudio.DTE.17.0", L"VisualStudio.DTE.16.0", L"VisualStudio.DTE.15.0" };
    bool connected = false;
    QString connectedVersionName;
    CComPtr<IUnknown> pUnk;

    for (const auto& versionProgID : vsVersions) {
        hr = CLSIDFromProgID(versionProgID, &clsid);
        if (SUCCEEDED(hr)) {
            hr = GetActiveObject(clsid, NULL, &pUnk);
            if (SUCCEEDED(hr)) {
                connected = true;
                connectedVersionName = QString::fromWCharArray(versionProgID);
                break;
            }
        }
    }

    CComPtr<IDispatch> pItemOperations;
    if (!connected) {
        emit logMessage(QString::fromLocal8Bit("警告: 未连接 VS，所有代码文件将直接复制(不解密)。"));
    }
    else {
        hr = pUnk->QueryInterface(IID_IDispatch, (void**)&pDTE);
        emit logMessage(QString::fromLocal8Bit("已连接: ") + connectedVersionName);
        CComVariant itemOpsResult;
        hr = GetProperty(pDTE, L"ItemOperations", itemOpsResult);
        if (SUCCEEDED(hr) && itemOpsResult.vt == VT_DISPATCH) {
            pItemOperations = itemOpsResult.pdispVal;
        }
    }

    // 2. 开始递归处理
    QString cleanSourceDir = QDir::cleanPath(sourceDir);
    QString cleanDestDir = QDir::cleanPath(destDir);

    emit logMessage(QString::fromLocal8Bit("源根目录: ") + cleanSourceDir);
    emit logMessage(QString::fromLocal8Bit("备份目标: ") + cleanDestDir);

    // 开始递归
    processDirectoryRecursively(pDTE, pItemOperations, cleanSourceDir, cleanDestDir);

    CoUninitialize();
    emit finished();
}

// [核心修改] 递归遍历函数
void DecryptionWorker::processDirectoryRecursively(IDispatch* pDTE, IDispatch* pItemOperations, const QString& currentSourceDir, const QString& currentDestDir)
{
    QDir dir(currentSourceDir);
    if (!dir.exists()) return;

    // 1. 确保当前层级的目标目录存在
    QDir targetDir(currentDestDir);
    if (!targetDir.exists()) {
        if (!targetDir.mkpath(".")) {
            emit logMessage(QString::fromLocal8Bit("错误: 无法创建目录 ") + currentDestDir);
            return;
        }
    }

    // 2. 获取所有文件和文件夹信息
    QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden);

    for (const QFileInfo& entry : entries) {
        QString fileName = entry.fileName();
        QString srcPath = entry.absoluteFilePath();
        QString dstPath = QDir(currentDestDir).filePath(fileName);

        if (entry.isDir()) {
            // [过滤] 如果是垃圾目录，直接跳过
            if (isIgnoredDir(fileName)) {
                // emit logMessage(QString::fromLocal8Bit("跳过忽略目录: ") + fileName);
                continue;
            }
            // 递归进入子目录
            processDirectoryRecursively(pDTE, pItemOperations, srcPath, dstPath);
        }
        else if (entry.isFile()) {
            // [过滤] 忽略垃圾文件后缀
            QString suffix = entry.suffix().toLower();
            if (suffix == "sdf" || suffix == "opensdf" || suffix == "suo" || suffix == "user" || suffix == "idb" || suffix == "pdb" || suffix == "ipch" || suffix == "tlog") {
                continue;
            }

            // 处理文件
            bool isCodeFile = (suffix == "h" || suffix == "cpp" || suffix == "hpp" || suffix == "c" || suffix == "cxx");

            if (isCodeFile && pItemOperations) {
                emit logMessage(QString::fromLocal8Bit("解密: ") + fileName);
                if (!processSingleEncryptedFile(pDTE, pItemOperations, srcPath, dstPath)) {
                    // 解密失败则回退到直接复制
                    emit logMessage(QString::fromLocal8Bit("  -> 解密失败，转为直接复制"));
                    QFile::copy(srcPath, dstPath);
                }
            }
            else {
                // emit logMessage(QString::fromLocal8Bit("复制: ") + fileName); // 减少刷屏
                if (QFile::exists(dstPath)) QFile::remove(dstPath);
                QFile::copy(srcPath, dstPath);
            }
        }
    }
}

// [保持不变] 具体的COM解密逻辑
bool DecryptionWorker::processSingleEncryptedFile(IDispatch* pDTE, IDispatch* pItemOperations, const QString& sourceFile, const QString& destFile)
{
    QString nativeSource = QDir::toNativeSeparators(sourceFile);
    HRESULT hr;
    CComVariant result;
    CComBSTR bstrFilePath((const wchar_t*)nativeSource.utf16());
    CComVariant p1(bstrFilePath);
    VARIANT params[] = { p1 };

    hr = CallMethod(pItemOperations, L"OpenFile", params, 1, result);
    if (FAILED(hr) || result.vt != VT_DISPATCH) return false;

    CComPtr<IDispatch> pWindow = result.pdispVal;
    result.Clear();

    CComVariant dummyResult;
    CallMethod(pWindow, L"Activate", NULL, 0, dummyResult);

    hr = GetProperty(pDTE, L"ActiveDocument", result);
    if (FAILED(hr)) return false;
    CComPtr<IDispatch> pDocument = result.pdispVal;
    result.Clear();

    CComVariant pTextDocName("TextDocument");
    VARIANT objParams[] = { pTextDocName };
    hr = CallMethod(pDocument, L"Object", objParams, 1, result);
    if (FAILED(hr)) return false;
    CComPtr<IDispatch> pTextDocument = result.pdispVal;
    result.Clear();

    hr = GetProperty(pTextDocument, L"Selection", result);
    if (FAILED(hr)) return false;
    CComPtr<IDispatch> pTextSelection = result.pdispVal;
    result.Clear();

    dummyResult.Clear();
    CallMethod(pTextSelection, L"SelectAll", NULL, 0, dummyResult);

    hr = GetProperty(pTextSelection, L"Text", result);
    if (FAILED(hr)) return false;
    std::string decrypted_content = BstrToStdString(result.bstrVal);
    result.Clear();

    CComVariant pSaveChanges(0);
    VARIANT closeParams[] = { pSaveChanges };
    dummyResult.Clear();
    CallMethod(pWindow, L"Close", closeParams, 1, dummyResult);

    // 确保父目录存在
    QFileInfo destInfo(destFile);
    QDir dir = destInfo.dir();
    if (!dir.exists()) dir.mkpath(".");

    QFile file(destFile);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(decrypted_content.c_str(), decrypted_content.length());
        file.close();
        return true;
    }
    return false;
}