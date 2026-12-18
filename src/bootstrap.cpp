// Self-extracting ELF. The final 20 decimal digits locate the tar payload.
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>
namespace fs = std::filesystem;
static volatile sig_atomic_t child = 0;
static void forward(int sig) {
  if (child > 0)
    kill(child, sig);
}
static int waitFor(pid_t id) {
  if (id < 1)
    return 1;
  int code;
  while (waitpid(id, &code, 0) < 0)
    if (errno != EINTR)
      return 1;
  return WIFEXITED(code) ? WEXITSTATUS(code) : 128 + WTERMSIG(code);
}
int main(int argc, char **argv) {
  auto root = fs::canonical("/proc/self/exe").parent_path();
  std::ifstream f("/proc/self/exe", std::ios::binary);
  f.seekg(-20, std::ios::end);
  long offset;
  if (!(f >> offset) || offset <= 0)
    return 1;
  char dir[] = "/tmp/neuraldeck-XXXXXX";
  if (!mkdtemp(dir))
    return 1;
  auto extract = fork();
  if (!extract) {
    auto fd = open("/proc/self/exe", O_RDONLY | O_CLOEXEC);
    if (fd < 0 || lseek(fd, offset, SEEK_SET) < 0 || dup2(fd, 0) < 0)
      _exit(1);
    unsetenv("TAR_OPTIONS");
    execl("/usr/bin/tar", "tar", "--zstd", "-xf", "-", "-C", dir, nullptr);
    _exit(1);
  }
  int result = waitFor(extract);
  if (!result) {
    auto id = fork();
    if (!id) {
      prctl(PR_SET_PDEATHSIG, SIGTERM);
      setenv("NEURALDECK_APPDIR", root.c_str(), 1);
      setenv("LD_LIBRARY_PATH", dir, 1);
      setenv("GIO_EXTRA_MODULES", (fs::path(dir) / "gio").c_str(), 1);
      execv((fs::path(dir) / "app").c_str(), argv);
      _exit(1);
    }
    child = id;
    for (int sig : {SIGTERM, SIGINT, SIGHUP})
      signal(sig, forward);
    result = waitFor(id);
    child = 0;
  }
  std::error_code ec;
  fs::remove_all(dir, ec);
  return result;
}
