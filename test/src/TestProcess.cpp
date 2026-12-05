// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The XCSoar Project

#include "system/Process.hpp"
#include "TestUtil.hpp"

#include <cerrno>
#include <cstdlib>
#include <stdexcept>
#include <system_error>

#include <poll.h>
#include <unistd.h>

using namespace std::chrono_literals;

static bool
Throws(const char *const*argv, std::chrono::steady_clock::duration timeout)
{
  try {
    RunReadOutput(argv, timeout, 100);
    return false;
  } catch (const std::runtime_error &) {
    return true;
  }
}

int
main()
{
  plan_tests(8);

  const char *const echo[]{"/bin/sh", "-c", "echo hello", nullptr};
  ok1(RunReadOutput(echo, 10s, 100) == "hello\n");

  /* the rest of a long output is read, but not kept */
  const char *const yes[]{"/bin/sh", "-c", "head -c 100000 /dev/zero",
                          nullptr};
  ok1(RunReadOutput(yes, 10s, 10).size() == 10);

  const char *const fail[]{"/bin/sh", "-c", "exit 3", nullptr};
  ok1(Throws(fail, 10s));

  /* A grandchild inherits the write end until it exits. */
  int fds[2];
  if (pipe(fds) < 0)
    return EXIT_FAILURE;

  const char *const sleep[]{"/bin/sh", "-c", "sleep 10 & wait", nullptr};
  ok1(Throws(sleep, 100ms));
  close(fds[1]);
  struct pollfd reader{fds[0], POLLIN, 0};
  ok1(poll(&reader, 1, 1000) == 1 && (reader.revents & POLLHUP));
  close(fds[0]);

  /* closing the output does not end the wait for the program */
  const char *const hang[]{"/bin/sh", "-c", "exec >&-; sleep 10",
                           nullptr};
  ok1(Throws(hang, 200ms));

  const char *const missing[]{"/nonexistent", nullptr};
  ok1(Throws(missing, 10s));

  /* the reason why it could not be started */
  try {
    RunReadOutput(missing, 10s, 100);
    ok1(false);
  } catch (const std::system_error &e) {
    ok1(e.code().value() == ENOENT);
  }

  return exit_status();
}
