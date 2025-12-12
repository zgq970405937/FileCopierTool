#include "decryptionworker.h"
#include <fstream>
#include <windows.h>
#include <atlbase.h>
#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

// --- 所有辅助函数 (HResultToString, GetProperty, CallMethod, BstrToStdString) 保持不变 ---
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

DecryptionWorker::DecryptionWorker(QObject *parent) : QObject(parent) {}

// [重写] 主处理函数，负责递归遍历和任务分发
void DecryptionWorker::processFiles(const QString& sourceDir, const QString& destDir)
{
	// --- COM 初始化和连接部分 (保持不变) ---
	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	if (FAILED(hr)) { emit errorOccurred(QString::fromLocal8Bit("错误: 线程内 COM 初始化失败。")); emit finished(); return; }

	CComPtr<IDispatch> pDTE;
	// ... (所有获取 pDTE 的代码保持不变) ...
	CLSID clsid;
	hr = CLSIDFromProgID(L"VisualStudio.DTE.15.0", &clsid);
	if (FAILED(hr)) { emit errorOccurred(QString::fromLocal8Bit("错误: 找不到 VS2017 COM 对象。")); CoUninitialize(); emit finished(); return; }
	CComPtr<IUnknown> pUnk;
	hr = GetActiveObject(clsid, NULL, &pUnk);
	if (FAILED(hr)) { emit errorOccurred(QString::fromLocal8Bit("错误: 找不到正在运行的 VS2017 实例。")); CoUninitialize(); emit finished(); return; }
	hr = pUnk->QueryInterface(IID_IDispatch, (void**)&pDTE);
	if (FAILED(hr) || pDTE == nullptr) { emit errorOccurred(QString::fromLocal8Bit("错误: 无法连接到 VS DTE 接口。")); CoUninitialize(); emit finished(); return; }

	emit logMessage(QString::fromLocal8Bit("成功连接到 Visual Studio 2017 实例!"));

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

		// 使用 recursive_directory_iterator 进行深度遍历
		for (const auto& entry : fs::recursive_directory_iterator(source_base_path)) {
			// 计算源文件相对于源根目录的路径
			fs::path relative_path = fs::relative(entry.path(), source_base_path);
			// 计算出它在目标目录中应有的完整路径
			fs::path dest_path = dest_base_path / relative_path;

			if (entry.is_directory()) {
				// 如果是目录，就在目标位置创建它
				fs::create_directories(dest_path);
				emit logMessage(QString::fromLocal8Bit("创建目录: ") + QString::fromStdWString(dest_path.wstring()));
			}
			else if (entry.is_regular_file()) {
				// 如果是文件，判断其类型
				std::string extension = entry.path().extension().string();
				// 转换为小写以便比较
				std::transform(extension.begin(), extension.end(), extension.begin(),
					[](unsigned char c) { return ::tolower(c); }); // <-- 在 tolower 前面加上 ::

				if (extension == ".h" || extension == ".cpp") {
					// 如果是 .h 或 .cpp 文件，调用解密流程
					emit logMessage(QString::fromLocal8Bit("\n正在解密文件: ") + QString::fromStdWString(entry.path().filename().wstring()));
					processSingleEncryptedFile(pDTE, pItemOperations, entry.path(), dest_path);
				}
				else {
					// 否则，直接复制文件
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

// [新增] 真正执行COM自动化解密的函数
bool DecryptionWorker::processSingleEncryptedFile(IDispatch* pDTE, IDispatch* pItemOperations, const fs::path& sourceFile, const fs::path& destFile)
{
	HRESULT hr;

	// 使用 ItemOperations.OpenFile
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

	// --- 文件写入操作 ---
	fs::path final_dest_path = destFile;
	// 构造临时 .txt 文件路径
	fs::path temp_txt_path = final_dest_path.parent_path() / (final_dest_path.stem().wstring() + L".txt");

	std::ofstream txt_file(temp_txt_path, std::ios::out | std::ios::binary);
	if (!txt_file.is_open()) {
		emit logMessage(QString::fromLocal8Bit("  -> 错误: 无法创建 .txt 文件。"));
		return false;
	}
	txt_file.write(decrypted_content.c_str(), decrypted_content.length());
	txt_file.close();

	// 重命名/复制
	std::error_code ec;
	// 确保目标文件不存在，以防 rename 失败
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