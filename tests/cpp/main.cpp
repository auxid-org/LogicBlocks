// Auxid: The Rigid C++ Platform.
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
// http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <auxid/macros.hpp>

#include <iostream>

import auxid;
import auxid.test;

using namespace au;

int main(int argc, char *argv[])
{
  AU_UNUSED(argc);
  AU_UNUSED(argv);

  auxid::MainThreadGuard _main_thread_guard;

  detail::write_stdout(console::GREEN);
  detail::write_stdout("\n================================\n");
  detail::write_stdout("   LogicBlocks - Unit Test Suite\n");
  detail::write_stdout("================================\n");
  detail::write_stdout(console::RESET);
  detail::write_stdout("\n");

  return test::TestRegistry::run_all();
}
