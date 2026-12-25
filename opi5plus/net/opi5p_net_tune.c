#include <errno.h>
#include <fcntl.h>
#include <linux/ethtool.h>
#include <linux/sockios.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

static int write_str(const char *path, const char *val)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        return -errno;
    }
    ssize_t n = write(fd, val, strlen(val));
    int saved = (n < 0) ? -errno : 0;
    close(fd);
    return saved;
}

static void log_kmsg(const char *msg)
{
    int fd = open("/dev/kmsg", O_WRONLY);
    if (fd >= 0) {
        (void)write(fd, msg, strlen(msg));
        close(fd);
    }
    fputs(msg, stdout);
}

static int find_iface_irq(const char *ifname)
{
    FILE *fp = fopen("/proc/interrupts", "r");
    if (!fp) {
        return -1;
    }
    char line[512];
    int found = -1;
    while (fgets(line, sizeof(line), fp)) {
        char *colon = strchr(line, ':');
        if (!colon) {
            continue;
        }
        char *end = line + strlen(line);
        while (end > colon && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' ' || end[-1] == '\t')) {
            *--end = '\0';
        }
        char *tok = end;
        while (tok > colon && tok[-1] != ' ' && tok[-1] != '\t') {
            --tok;
        }
        if (strcmp(tok, ifname) == 0) {
            *colon = '\0';
            found = atoi(line);
            break;
        }
    }
    fclose(fp);
    return found;
}

static int disable_eee(const char *ifname)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        return -errno;
    }
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);

    struct ethtool_eee eee;
    memset(&eee, 0, sizeof(eee));
    eee.cmd = ETHTOOL_GEEE;
    ifr.ifr_data = (void *)&eee;
    if (ioctl(fd, SIOCETHTOOL, &ifr) < 0) {
        int err = -errno;
        close(fd);
        return err;
    }
    if (eee.eee_enabled == 0 && eee.tx_lpi_enabled == 0) {
        close(fd);
        return 0;
    }
    eee.cmd = ETHTOOL_SEEE;
    eee.eee_enabled = 0;
    eee.tx_lpi_enabled = 0;
    int ret = (ioctl(fd, SIOCETHTOOL, &ifr) < 0) ? -errno : 0;
    close(fd);
    return ret;
}

static void apply_sysctls(void)
{
    write_str("/proc/sys/net/core/rmem_max", "16777216");
    write_str("/proc/sys/net/core/wmem_max", "16777216");
    write_str("/proc/sys/net/ipv4/tcp_rmem", "4096 131072 16777216");
    write_str("/proc/sys/net/ipv4/tcp_wmem", "4096 131072 16777216");
    write_str("/proc/sys/net/core/netdev_max_backlog", "4096");
    write_str("/proc/sys/net/core/rps_sock_flow_entries", "32768");
    write_str("/proc/sys/net/core/default_qdisc", "fq");
    write_str("/proc/sys/net/ipv4/tcp_congestion_control", "bbr");
}

static void apply_rps(const char *ifname)
{
    char path[256];
    snprintf(path, sizeof(path), "/sys/class/net/%s/queues/rx-0/rps_cpus", ifname);
    write_str(path, "f0");
    snprintf(path, sizeof(path), "/sys/class/net/%s/queues/rx-0/rps_flow_cnt", ifname);
    write_str(path, "4096");
}

int main(void)
{
    apply_sysctls();
    apply_rps("eth0");
    apply_rps("eth1");

    int irq0 = -1;
    int irq1 = -1;
    int eee0 = -1;
    int eee1 = -1;

    for (int attempt = 0; attempt < 60; ++attempt) {
        if (irq0 < 0) {
            irq0 = find_iface_irq("eth0");
            if (irq0 >= 0) {
                char p[128];
                snprintf(p, sizeof(p), "/proc/irq/%d/smp_affinity_list", irq0);
                write_str(p, "4");
                apply_rps("eth0");
                eee0 = disable_eee("eth0");
            }
        }
        if (irq1 < 0) {
            irq1 = find_iface_irq("eth1");
            if (irq1 >= 0) {
                char p[128];
                snprintf(p, sizeof(p), "/proc/irq/%d/smp_affinity_list", irq1);
                write_str(p, "5");
                apply_rps("eth1");
                eee1 = disable_eee("eth1");
            }
        }
        if (irq0 >= 0 && irq1 >= 0) {
            break;
        }
        usleep(500000);
    }

    char summary[256];
    snprintf(summary, sizeof(summary),
             "opi5p_net_tune: applied 2.5G tuning eth0(irq=%d,cpu=4,eee_rc=%d) eth1(irq=%d,cpu=5,eee_rc=%d) rps=f0 bbr/fq\n",
             irq0, eee0, irq1, eee1);
    log_kmsg(summary);
    return 0;
}
