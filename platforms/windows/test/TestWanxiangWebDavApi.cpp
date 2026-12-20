// SPDX-License-Identifier: GPL-3.0-only
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include "WebDavSync.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <system_error>

namespace fs = std::filesystem;
using namespace weasel::webdav;
constexpr char kHeader[] = "#@/db_type\tuserdb\n#@/record_count\t0\n#\n";

// A wide-character std::cerr stream cannot convert Chinese to the console's ANSI code page and silently
// drops the message on CI, so write the diagnostic as UTF-8 instead.
void Report(const std::wstring& message) {
  if (message.empty()) return;
  const int bytes = WideCharToMultiByte(CP_UTF8, 0, message.data(),
      static_cast<int>(message.size()), nullptr, 0, nullptr, nullptr);
  if (bytes <= 0) { std::cerr << "<WebDAV error>\n"; return; }
  std::string text(static_cast<size_t>(bytes), '\0');
  WideCharToMultiByte(CP_UTF8, 0, message.data(),
      static_cast<int>(message.size()), text.data(), bytes, nullptr, nullptr);
  std::cerr << text << '\n';
}

int wmain(int argc, wchar_t** argv) {
  assert(argc == 3);
  // XmlLite (used by the WebDAV XML listing parser) requires COM to be initialized.
  // The real settings UI runs inside WeaselDeployer, which already calls CoInitialize;
  // this standalone test process has to do it itself.
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(com)) {
    std::cerr << "CoInitializeEx failed: " << static_cast<unsigned long>(com) << '\n';
    return 1;
  }
  struct ComScope {
    ~ComScope() { CoUninitialize(); }
  } com_scope;
  const fs::path workspace = argv[2];
  const auto root = workspace / L"sync";
  const auto windows = root / L"Windows+1" / L"wanxiang.userdb.tsv";
  const auto android = root / L"Android" / L"wanxiang.userdb.tsv";
  const auto state = workspace / L"state";
  fs::create_directories(windows.parent_path());
  {
    std::ofstream output(windows, std::ios::binary);
    output << kHeader << "# windows\n";
    assert(output.good());
  }

  Settings settings;
  settings.server = argv[1];
  settings.username = L"tester";
  settings.password = L"fixture";
  std::wstring connection_error;
  if (!TestConnection(settings, connection_error)) {
    Report(connection_error);
    return 1;
  }
  int imports = 0;
  const auto apply = [&](const std::function<void()>& publish) {
    ++imports;
    assert(!fs::exists(android));
    publish();
    assert(fs::is_regular_file(android));
    return true;
  };
  auto sync = [&](size_t sent, size_t received) {
    Outcome result;
    if (!SyncSnapshots(settings, root, state, L"Windows+1", apply, result)) {
      Report(result.error);
      for (const auto& failure : result.failures)
        Report(failure);
      return false;
    }
    return result.uploaded == sent && result.downloaded == received &&
           result.conflicts == 0;
  };
  if (!sync(1, 1))
    return 2;
  {
    std::ifstream input(android, std::ios::binary);
    const std::string bytes(std::istreambuf_iterator<char>{input},
                            std::istreambuf_iterator<char>{});
    if (bytes != std::string(kHeader) + "# android\n")
      return 3;
  }
  // Rime can change the write time without changing the user dictionary.
  fs::last_write_time(windows, fs::file_time_type::clock::now());
  if (!sync(0, 0))
    return 4;
  {
    std::ofstream output(windows, std::ios::binary | std::ios::app);
    output << "# changed\n";
    assert(output.good());
  }
  if (!sync(1, 0) || imports != 1)
    return 5;
  return 0;
}
