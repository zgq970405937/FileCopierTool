#include "decryptionworker.h"
#include <fstream>
#include <windows.h>
#include <atlbase.h>
#include <algorithm>
#include <cctype>
#include <vector> // 新增

namespace fs = std::filesystem;

// --- 所有辅助函数保持不变 ---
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

void DecryptionWorker::processFiles(const QString& sourceDir, const QString& destDir)
{
	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	if (FAILED(hr)) { emit errorOccurred(QString::fromLocal8Bit("错误: 线程内 COM 初始化失败。")); emit finished(); return; }

	CComPtr<IDispatch> pDTE;
	CLSID clsid;

	// [修改] 智能尝试连接不同版本的 Visual Studio
	// 优先尝试 VS 2022 (17.0), 然后是 2019 (16.0), 最后是 2017 (15.0)
	std::vector<const wchar_t*> vsVersions = {
		L"VisualStudio.DTE.17.0", // VS 2022
		L"VisualStudio.DTE.16.0", // VS 2019
		L"VisualStudio.DTE.15.0"  // VS 2017
	};

	bool connected = false;
	QString connectedVersionName;

	CComPtr<IUnknown> pUnk;

	for (const auto& versionProgID : vsVersions) {
		hr = CLSIDFromProgID(versionProgID, &clsid);
		if (SUCCEEDED(hr)) {
			// 尝试获取该版本正在运行的实例
			hr = GetActiveObject(clsid, NULL, &pUnk);
			if (SUCCEEDED(hr)) {
				connected = true;
				connectedVersionName = QString::fromWCharArray(versionProgID);
				break; // 成功连接，跳出循环
			}
		}
	}

	if (!connected) {
		emit errorOccurred(QString::fromLocal8Bit("错误: 未找到正在运行的 Visual Studio (支持 2022, 2019, 2017)。\n请手动打开 VS 窗口。"));
		CoUninitialize();
		emit finished();
		return;
	}

	hr = pUnk->QueryInterface(IID_IDispatch, (void**)&pDTE);
	if (FAILED(hr) || pDTE == nullptr) {
		emit errorOccurred(QString::fromLocal8Bit("错误: 无法连接到 VS DTE 接口。"));
		CoUninitialize();
		emit finished();
		return;
	}

	emit logMessage(QString::fromLocal8Bit("成功连接到实例: ") + connectedVersionName);

	try {
		CComVariant itemOpsResult;
		hr = GetProperty(pDTE, L"ItemOperations", itemOpsResult);
		if (FAILED(hr) || itemOpsResult.vt != VT_DISPATCH) {
			emit errorOccurred(QString::fromLocal8Bit("致命错误: 无法获取ItemOperations对象。 HRESULT: %1").arg(HResultToString(hr)));
			CoUninitialize(); emit finished(); return;
		}
		CComPtr<IDispatch> pItemOperations = itemOpsResult.pdispVal;

		fs::path source_base_path = sourceDir.toStdWString();
		fs::path dest_base_path = destDir.toStdWString();

		for (const auto& entry : fs::recursive_directory_iterator(source_base_path)) {
			fs::path relative_path = fs::relative(entry.path(), source_base_path);
			fs::path dest_path = dest_base_path / relative_path;

			if (entry.is_directory()) {
				fs::create_directories(dest_path);
				emit logMessage(QString::fromLocal8Bit("创建目录: ") + QString::fromStdWString(dest_path.wstring()));
			}
			else if (entry.is_regular_file()) {
				std::string extension = entry.path().extension().string();
				std::transform(extension.begin(), extension.end(), extension.begin(),
					[](unsigned char c) { return ::tolower(c); });

				if (extension == ".h" || extension == ".cpp") {
					emit logMessage(QString::fromLocal8Bit("\n正在解密文件: ") + QString::fromStdWString(entry.path().filename().wstring()));
					processSingleEncryptedFile(pDTE, pItemOperations, entry.path(), dest_path);
				}
				else {
					emit logMessage(QString::fromLocal8Bit("直接复制文件: ") + QString::fromStdWString(entry.path().filename().wstring()));
					std::error_code ec;
					fs::copy(entry.path(), dest_path, fs::copy_options::overwrite_existing, ec);
					if (ec) {
						emit logMessage(QString::fromLocal8Bit("  -> 错误: 复制失败: ") + QString::fromStdString(ec.message()));
					}
					else {
						emit logMessage(QString::fromLocal8Bit("  -> 成功复制到: ") + QString::fromStdWString(dest_path.wstring()));
					}
				}
			}
		}
	}
	catch (const std::exception& e) {
		emit errorOccurred(QString::fromLocal8Bit("文件系统错误: %1").arg(e.what()));
	}

	CoUninitialize();
	emit finished();
}

// [保持不变] 真正执行COM自动化解密的函数
bool DecryptionWorker::processSingleEncryptedFile(IDispatch* pDTE, IDispatch* pItemOperations, const fs::path& sourceFile, const fs::path& destFile)
{
	// ... 此函数的逻辑与 VS 版本无关，完全保持原样即可 ...
	HRESULT hr;
	CComVariant result;
	CComBSTR bstrFilePath(sourceFile.c_str());
	CComVariant p1(bstrFilePath);
	VARIANT params[] = { p1 };
	hr = CallMethod(pItemOperations, L"OpenFile", params, 1, result);

	if (FAILED(hr) || result.vt != VT_DISPATCH) {
		emit logMessage(QString::fromLocal8Bit("  -> 错误: VS 无法打开文件 (HRESULT: %1)").arg(HResultToString(hr)));
		return false;
	}
	CComPtr<IDispatch> pWindow = result.pdispVal;
	result.Clear();

	CComVariant dummyResult;
	CallMethod(pWindow, L"Activate", NULL, 0, dummyResult);

	hr = GetProperty(pDTE, L"ActiveDocument", result);
	if (FAILED(hr) || result.vt != VT_DISPATCH) return false;
	CComPtr<IDispatch> pDocument = result.pdispVal;
	result.Clear();

	p1 = "TextDocument";
	VARIANT objParams[] = { p1 };
	hr = CallMethod(pDocument, L"Object", objParams, 1, result);
	if (FAILED(hr) || result.vt != VT_DISPATCH) return false;
	CComPtr<IDispatch> pTextDocument = result.pdispVal;
	result.Clear();

	hr = GetProperty(pTextDocument, L"Selection", result);
	if (FAILED(hr) || result.vt != VT_DISPATCH) return false;
	CComPtr<IDispatch> pTextSelection = result.pdispVal;
	result.Clear();

	dummyResult.Clear();
	CallMethod(pTextSelection, L"SelectAll", NULL, 0, dummyResult);

	hr = GetProperty(pTextSelection, L"Text", result);
	if (FAILED(hr) || result.vt != VT_BSTR) return false;
	std::string decrypted_content = BstrToStdString(result.bstrVal);
	result.Clear();

	p1 = 0;
	VARIANT closeParams[] = { p1 };
	dummyResult.Clear();
	CallMethod(pWindow, L"Close", closeParams, 1, dummyResult);

	fs::path final_dest_path = destFile;
	fs::path temp_txt_path = final_dest_path.parent_path() / (final_dest_path.stem().wstring() + L".txt");

	std::ofstream txt_file(temp_txt_path, std::ios::out | std::ios::binary);
	if (!txt_file.is_open()) {
		emit logMessage(QString::fromLocal8Bit("  -> 错误: 无法创建 .txt 文件。"));
		return false;
	}
	txt_file.write(decrypted_content.c_str(), decrypted_content.length());
	txt_file.close();

	std::error_code ec;
	if (fs::exists(final_dest_path)) {
		fs::remove(final_dest_path);
	}
	fs::rename(temp_txt_path, final_dest_path, ec);
	if (ec) {
		emit logMessage(QString::fromLocal8Bit("  -> 错误: 重命名失败: ") + QString::fromStdString(ec.message()));
		return false;
	}

	emit logMessage(QString::fromLocal8Bit("  -> 解密并保存成功: ") + QString::fromStdWString(final_dest_path.wstring()));
	return true;
}