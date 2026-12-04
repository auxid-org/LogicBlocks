// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <cstdio>
#include <utility>

import auxid;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  [[nodiscard]] auto load_error_name(LoadError err) noexcept -> const char *
  {
    switch (err)
    {
    case LoadError::TooSmall:
      return "TooSmall";
    case LoadError::BadMagic:
      return "BadMagic";
    case LoadError::UnsupportedVersion:
      return "UnsupportedVersion";
    case LoadError::SizeMismatch:
      return "SizeMismatch";
    case LoadError::BadDirectory:
      return "BadDirectory";
    case LoadError::BadHash:
      return "BadHash";
    case LoadError::BadStrings:
      return "BadStrings";
    case LoadError::BadTypes:
      return "BadTypes";
    case LoadError::BadGraphs:
      return "BadGraphs";
    case LoadError::BadFunctions:
      return "BadFunctions";
    case LoadError::BadGroups:
      return "BadGroups";
    case LoadError::BadExtensions:
      return "BadExtensions";
    case LoadError::BadKeys:
      return "BadKeys";
    case LoadError::BadFolders:
      return "BadFolders";
    case LoadError::BadTemplates:
      return "BadTemplates";
    }
    return "Unknown";
  }
} // namespace

int main(int argc, char **argv)
{
  if (argc != 2)
  {
    const char *prog = (argc > 0 && argv[0]) ? argv[0] : "lbp-dump";
    std::fprintf(stderr, "Usage: %s <file.lbp>\n", prog);
    return 2;
  }

  auxid::MainThreadGuard main_thread_guard;

  std::FILE *fp = std::fopen(argv[1], "rb");
  if (!fp)
  {
    std::fprintf(stderr, "lbp-dump: cannot open '%s'\n", argv[1]);
    return 1;
  }

  Vec<u8> bytes;
  u8 buf[65536];
  for (;;)
  {
    const usize n = std::fread(buf, 1u, sizeof(buf), fp);
    if (n > 0u)
    {
      const usize old = bytes.size();
      bytes.resize(old + n);
      for (usize i = 0u; i < n; ++i)
        bytes[old + i] = buf[i];
    }
    if (n < sizeof(buf))
    {
      if (std::ferror(fp))
      {
        std::fclose(fp);
        std::fprintf(stderr, "lbp-dump: read error on '%s'\n", argv[1]);
        return 1;
      }
      break;
    }
  }
  std::fclose(fp);

  auto res = Project::load(Span<const u8>(bytes.data(), bytes.size()), false);
  if (res.is_err())
  {
    std::fprintf(stderr, "lbp-dump: %s\n", load_error_name(res.unwrap_err()));
    return 1;
  }

  au::memory::Box<Project> proj = std::move(res).unwrap();
  const String text = proj->to_text();
  if (!text.empty())
    std::fwrite(text.data(), 1u, text.size(), stdout);
  return 0;
}
