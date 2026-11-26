// Private Cursor Studio for Linux (X11) - entry point.
#include <fcntl.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "lxapp.hpp"

namespace pcs::lx {
volatile sig_atomic_t g_quitSignal = 0, g_panelSignal = 0;
}

static std::string LockPath() {
  const char* rt = std::getenv("XDG_RUNTIME_DIR");
  char buf[512];
  if (rt && *rt) std::snprintf(buf, sizeof buf, "%s/private-cursor-studio.pid", rt);
  else std::snprintf(buf, sizeof buf, "/tmp/private-cursor-studio-%u.pid", static_cast<unsigned>(getuid()));
  return buf;
}

static long ReadPid() {
  FILE* f = std::fopen(LockPath().c_str(), "r");
  if (!f) return 0;
  long pid = 0;
  if (std::fscanf(f, "%ld", &pid) != 1) pid = 0;
  std::fclose(f);
  return pid;
}

static void Usage() {
  std::puts(
      "Private Cursor Studio 1.2.0 (Linux / X11)\n"
      "  private-cursor-studio            start (opens the control panel)\n"
      "  --minimized                      start without opening the panel\n"
      "  --panel                          show the panel of the running instance\n"
      "  --quit                           ask the running instance to exit\n"
      "  --force                          show overlays even if no compositor is detected\n"
      "  --selftest                       run the built-in checks and exit\n"
      "  --version | --help\n"
      "Needs an X11 session with a compositing window manager. Fully offline: no network code, no telemetry.");
}

int main(int argc, char** argv) {
  bool force = false, minimized = false, quit = false, panel = false, selftest = false;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--help" || a == "-h") { Usage(); return 0; }
    if (a == "--version") { std::puts("1.2.0"); return 0; }
    if (a == "--force") force = true;
    else if (a == "--minimized") minimized = true;
    else if (a == "--quit") quit = true;
    else if (a == "--panel") panel = true;
    else if (a == "--selftest") selftest = true;
    else if (a.rfind("--display=", 0) == 0) setenv("DISPLAY", a.c_str() + 10, 1);
    else { std::fprintf(stderr, "unknown option: %s\n", a.c_str()); Usage(); return 64; }
  }
  if (selftest) return pcs::lx::RunSelfTest();
  if (quit || panel) {
    long pid = ReadPid();
    if (pid > 0 && kill(static_cast<pid_t>(pid), quit ? SIGTERM : SIGUSR1) == 0) return 0;
    std::fprintf(stderr, "Private Cursor Studio is not running.\n");
    return quit ? 0 : 1;
  }
  // single instance: an exclusive lock on the pid file
  int fd = open(LockPath().c_str(), O_RDWR | O_CREAT, 0600);
  if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) != 0) {
    long pid = ReadPid();
    if (pid > 0) kill(static_cast<pid_t>(pid), SIGUSR1);  // already running: just show its panel
    std::fprintf(stderr, "Already running (pid %ld) - showing its control panel.\n", pid);
    return 0;
  }
  if (fd >= 0) {
    if (ftruncate(fd, 0) == 0) { char b[32]; int n = std::snprintf(b, sizeof b, "%ld\n", static_cast<long>(getpid())); if (write(fd, b, static_cast<size_t>(n)) < 0) {} }
  }
  struct sigaction sa;
  std::memset(&sa, 0, sizeof sa);
  sa.sa_handler = [](int) { pcs::lx::g_quitSignal = 1; };
  sigaction(SIGINT, &sa, nullptr);
  sigaction(SIGTERM, &sa, nullptr);
  sigaction(SIGHUP, &sa, nullptr);
  sa.sa_handler = [](int) { pcs::lx::g_panelSignal = 1; };
  sigaction(SIGUSR1, &sa, nullptr);
  signal(SIGPIPE, SIG_IGN);
  pcs::lx::LxApp app;
  int rc = app.Run(force, minimized);
  if (fd >= 0) unlink(LockPath().c_str());
  return rc;
}
