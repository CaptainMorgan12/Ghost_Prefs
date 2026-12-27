// ghost-prefs-pageout <process>: moves the memory of one Firefox tab out (process_madvise, Linux 5.10 and newer). It comes back by itself when the tab is selected.
// The package gives this program one right, CAP_SYS_NICE, which the kernel asks for. So it does nothing else, and refuses everything that is not a tab of Firefox, of the same user, in the background.
// ghost-prefs-pageout --test: 0 if the right and the function of the kernel are there.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <linux/capability.h>
#include <string>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

static std::string read(const std::string &path) {
    std::string s;
    if (FILE *f = fopen(path.c_str(), "re")) { char b[4096]; for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) s.append(b, n); fclose(f); }
    return s;
}

static bool tab(const std::string &dir) {          // "/…/firefox… -contentproc … tab", parts separated by zeros or spaces
    std::string c = read(dir + "/cmdline");
    for (char &x : c) if (!x) x = ' ';
    while (!c.empty() && c.back() == ' ') c.pop_back();
    const std::string program = c.substr(0, c.find(' '));
    return program.find("firefox") != std::string::npos && c.find(" -contentproc ") != std::string::npos && c.size() > 4 && c.compare(c.size() - 4, 4, " tab") == 0;
}

static bool right() {
    __user_cap_header_struct h{_LINUX_CAPABILITY_VERSION_3, 0};
    __user_cap_data_struct d[2]{};
    return syscall(SYS_capget, &h, d) == 0 && (d[0].effective & (1u << CAP_SYS_NICE));
}

int main(int argc, char **argv) {
    constexpr int PAGEOUT = 21;                    // MADV_PAGEOUT
    if (argc != 2) return 2;
    if (!strcmp(argv[1], "--test")) return right() && (syscall(SYS_process_madvise, -1, nullptr, 0, PAGEOUT, 0) == 0 || errno != ENOSYS) ? 0 : 1;
    char *end = nullptr;
    const long pid = strtol(argv[1], &end, 10);
    if (pid <= 1 || *end) return 2;
    const int fd = int(syscall(SYS_pidfd_open, pid, 0));      // from here on it is this process, also if the number is used again
    const std::string dir = "/proc/" + std::to_string(pid);
    struct stat s {};
    if (fd < 0 || stat(dir.c_str(), &s) != 0 || s.st_uid != getuid() || !tab(dir) || atoi(read(dir + "/oom_score_adj").c_str()) < 200) return 3;
    const std::string maps = read(dir + "/maps");
    long done = 0;
    for (size_t a = 0; a < maps.size();) {
        const size_t e = maps.find('\n', a);
        const std::string line = maps.substr(a, e - a);
        a = e == std::string::npos ? maps.size() : e + 1;
        unsigned long from = 0, to = 0;
        char mode[8] = "";
        if (sscanf(line.c_str(), "%lx-%lx %7s", &from, &to, mode) != 3 || mode[1] != 'w' || mode[3] != 'p') continue;      // the private memory of the page
        for (; from < to;) {
            const unsigned long n = to - from < 8388608 ? to - from : 8388608;
            iovec v{reinterpret_cast<void *>(from), n};
            done += syscall(SYS_process_madvise, fd, &v, 1, PAGEOUT, 0) > 0;
            from += n;
        }
        if (atoi(read(dir + "/oom_score_adj").c_str()) < 200) break;      // selected meanwhile
    }
    return done ? 0 : 1;
}
