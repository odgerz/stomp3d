#include "stomp3d.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

static void set_nonblock(int fd) {
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
}

static void reset_rx(NetContext *nc) {
    nc->rx_len    = 0;
    nc->rx_buf[0] = '\0';
}

static void drop_peer(NetContext *nc, GameState *gs, const char *reason) {
    if (nc->peer_fd >= 0) {
        close(nc->peer_fd);
        nc->peer_fd = -1;
    }
    nc->connecting = false;
    nc->connected  = false;
    reset_rx(nc);
    snprintf(nc->status, sizeof(nc->status), "%s", reason ? reason : "PEER DISCONNECTED");

    /* Hand P2 back to AI cleanly when remote peer drops on host/bridge */
    if (gs && (nc->role == NET_HOST || nc->role == NET_BRIDGE)) {
        memset(&gs->remote_in, 0, sizeof(gs->remote_in));
        gs->has_remote_in = false;
        if (gs->mech_count >= 2) {
            gs->mechs[1].is_remote = false;
            gs->mechs[1].throttle  = 0.0f;
            gs->mechs[1].jump_active = false;
        }
    }
}

/*
 * Strict spec parser:
 *  - If allow_unix && spec starts with '/' or '.' -> Unix domain socket path
 *  - Otherwise expects "[host:]port" (host optional for --host, required for --join)
 *  - Strictly validates port in 1..65535
 */
bool net_parse_spec(const char *spec, bool allow_unix, char *host_out, size_t host_sz, int *port_out, bool *is_unix_out) {
    if (!spec || !*spec) return false;
    if (is_unix_out) *is_unix_out = false;
    if (host_out && host_sz > 0) host_out[0] = '\0';
    if (port_out) *port_out = 0;

    if (allow_unix && (spec[0] == '/' || spec[0] == '.')) {
        if (strlen(spec) >= 104) return false;
        if (is_unix_out) *is_unix_out = true;
        if (host_out && host_sz > 0) snprintf(host_out, host_sz, "%s", spec);
        return true;
    }

    const char *colon = strrchr(spec, ':');
    const char *port_str = NULL;
    if (colon) {
        size_t hlen = (size_t)(colon - spec);
        if (host_out && host_sz > 0) {
            if (hlen >= host_sz) return false;
            memcpy(host_out, spec, hlen);
            host_out[hlen] = '\0';
        }
        port_str = colon + 1;
    } else {
        if (host_out && host_sz > 0) snprintf(host_out, host_sz, "0.0.0.0");
        port_str = spec;
    }

    if (!port_str || !*port_str) return false;
    char *endp = NULL;
    long p = strtol(port_str, &endp, 10);
    if (!endp || *endp != '\0' || p < 1 || p > 65535) return false;
    if (port_out) *port_out = (int)p;
    return true;
}

void net_init(NetContext *nc) {
    memset(nc, 0, sizeof(*nc));
    nc->listen_fd = -1;
    nc->peer_fd   = -1;
    snprintf(nc->status, sizeof(nc->status), "OFFLINE");
}

static bool bind_tcp_listener(NetContext *nc, const char *host, int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    set_nonblock(fd);

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port   = htons((uint16_t)port);
    if (!host || !*host || strcmp(host, "0.0.0.0") == 0) {
        sa.sin_addr.s_addr = INADDR_ANY;
    } else if (inet_pton(AF_INET, host, &sa.sin_addr) != 1) {
        close(fd);
        return false;
    }
    if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0 || listen(fd, 2) != 0) {
        close(fd);
        return false;
    }
    nc->listen_fd = fd;
    return true;
}

bool net_start_host(NetContext *nc, const char *spec) {
    net_init(nc);
    char host[128];
    int port = 0;
    bool is_u = false;
    if (!net_parse_spec(spec, false, host, sizeof(host), &port, &is_u)) {
        snprintf(nc->status, sizeof(nc->status), "INVALID HOST SPEC");
        return false;
    }
    if (!bind_tcp_listener(nc, host, port)) {
        snprintf(nc->status, sizeof(nc->status), "HOST BIND FAILED");
        return false;
    }
    nc->role = NET_HOST;
    nc->port = port;
    snprintf(nc->bind_host, sizeof(nc->bind_host), "%s", host);
    snprintf(nc->status, sizeof(nc->status), "HOSTING :%d", port);
    return true;
}

bool net_start_join(NetContext *nc, const char *spec) {
    net_init(nc);
    char host[128];
    int port = 0;
    bool is_u = false;
    if (!spec || !strchr(spec, ':')) {
        snprintf(nc->status, sizeof(nc->status), "INVALID JOIN SPEC");
        return false;
    }
    if (!net_parse_spec(spec, false, host, sizeof(host), &port, &is_u) || !host[0]) {
        snprintf(nc->status, sizeof(nc->status), "INVALID JOIN SPEC");
        return false;
    }

    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    char pstr[16];
    snprintf(pstr, sizeof(pstr), "%d", port);
    if (getaddrinfo(host, pstr, &hints, &res) != 0 || !res) {
        snprintf(nc->status, sizeof(nc->status), "HOST RESOLVE FAILED");
        return false;
    }

    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) { freeaddrinfo(res); return false; }
    set_nonblock(fd);
    int rc = connect(fd, res->ai_addr, res->ai_addrlen);
    int saved_err = errno;
    freeaddrinfo(res);
    if (rc < 0 && saved_err != EINPROGRESS) {
        close(fd);
        snprintf(nc->status, sizeof(nc->status), "CONNECT FAILED");
        return false;
    }
    nc->role       = NET_JOIN;
    nc->peer_fd    = fd;
    nc->port       = port;
    nc->connecting = (rc < 0 && saved_err == EINPROGRESS);
    nc->connected  = (rc == 0);
    reset_rx(nc);
    snprintf(nc->bind_host, sizeof(nc->bind_host), "%s", host);
    snprintf(nc->status, sizeof(nc->status), nc->connected ? "JOIN %.40s:%d" : "CONNECTING %.32s:%d", host, port);
    return true;
}

bool net_start_bridge(NetContext *nc, const char *spec) {
    net_init(nc);
    char host[256];
    int port = 0;
    bool is_u = false;
    if (!net_parse_spec(spec, true, host, sizeof(host), &port, &is_u)) {
        snprintf(nc->status, sizeof(nc->status), "INVALID BRIDGE SPEC");
        return false;
    }

    if (is_u) {
        struct stat st;
        if (lstat(host, &st) == 0) {
            if (!S_ISSOCK(st.st_mode)) {
                /* Refuse to unlink regular files, directories, or symlinks! */
                snprintf(nc->status, sizeof(nc->status), "BRIDGE ERROR: NOT A SOCKET");
                return false;
            }
            unlink(host);
        }
        int fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0) {
            snprintf(nc->status, sizeof(nc->status), "BRIDGE SOCKET FAILED");
            return false;
        }
        set_nonblock(fd);
        struct sockaddr_un su;
        memset(&su, 0, sizeof(su));
        su.sun_family = AF_UNIX;
        snprintf(su.sun_path, sizeof(su.sun_path), "%.103s", host);
        if (bind(fd, (struct sockaddr *)&su, sizeof(su)) != 0 || listen(fd, 2) != 0) {
            close(fd);
            snprintf(nc->status, sizeof(nc->status), "BRIDGE BIND FAILED");
            return false;
        }
        nc->listen_fd = fd;
        nc->is_unix   = true;
        snprintf(nc->unix_path, sizeof(nc->unix_path), "%s", host);
        snprintf(nc->status, sizeof(nc->status), "BRIDGE UNIX");
    } else {
        if (!bind_tcp_listener(nc, host, port)) {
            snprintf(nc->status, sizeof(nc->status), "BRIDGE BIND FAILED");
            return false;
        }
        nc->port = port;
        snprintf(nc->status, sizeof(nc->status), "BRIDGE :%d", port);
    }
    nc->role = NET_BRIDGE;
    return true;
}

void net_close(NetContext *nc) {
    if (nc->peer_fd >= 0)   { close(nc->peer_fd);   nc->peer_fd = -1; }
    if (nc->listen_fd >= 0) { close(nc->listen_fd); nc->listen_fd = -1; }
    if (nc->is_unix && nc->unix_path[0]) {
        struct stat st;
        if (lstat(nc->unix_path, &st) == 0 && S_ISSOCK(st.st_mode)) {
            unlink(nc->unix_path);
        }
        nc->unix_path[0] = '\0';
    }
    nc->connecting = false;
    nc->connected  = false;
    nc->role       = NET_NONE;
    reset_rx(nc);
    snprintf(nc->status, sizeof(nc->status), "OFFLINE");
}

/* ---------- Packet Encode / Decode (Line-Delimited Plain Text: I / S) ---------- */

int net_encode_state(const GameState *gs, char *buf, size_t buf_sz) {
    const Mech *p0 = &gs->mechs[0];
    const Mech *p1 = (gs->mech_count > 1) ? &gs->mechs[1] : p0;
    return snprintf(buf, buf_sz,
        "S %.2f %.2f %.2f %.3f %.3f %.1f %.1f %.2f %.2f %.2f %.3f %.3f %.1f %.1f %d %d\n",
        p0->pos.x, p0->pos.y, p0->pos.z, p0->leg_yaw, p0->torso_yaw, p0->heat, sim_mech_armor_pct(p0),
        p1->pos.x, p1->pos.y, p1->pos.z, p1->leg_yaw, p1->torso_yaw, p1->heat, sim_mech_armor_pct(p1),
        gs->game_over ? 1 : 0, gs->victory ? 1 : 0);
}

bool net_decode_state(const char *line, GameState *gs) {
    if (!line || line[0] != 'S') return false;
    float p0x, p0y, p0z, p0ly, p0ty, p0h, p0a;
    float p1x, p1y, p1z, p1ly, p1ty, p1h, p1a;
    int go = 0, vic = 0;
    int n = sscanf(line, "S %f %f %f %f %f %f %f %f %f %f %f %f %f %f %d %d",
                   &p0x, &p0y, &p0z, &p0ly, &p0ty, &p0h, &p0a,
                   &p1x, &p1y, &p1z, &p1ly, &p1ty, &p1h, &p1a, &go, &vic);
    if (n != 16) return false;
    if (!isfinite(p0x) || !isfinite(p0y) || !isfinite(p0z) ||
        !isfinite(p0ly) || !isfinite(p0ty) || !isfinite(p0h) || !isfinite(p0a) ||
        !isfinite(p1x) || !isfinite(p1y) || !isfinite(p1z) ||
        !isfinite(p1ly) || !isfinite(p1ty) || !isfinite(p1h) || !isfinite(p1a)) {
        return false;
    }
    if (gs->mech_count >= 2) {
        gs->mechs[1].pos = (Vec3){clampf(p0x, -ARENA_RADIUS, ARENA_RADIUS), clampf(p0y, -50.0f, 300.0f), clampf(p0z, -ARENA_RADIUS, ARENA_RADIUS)};
        gs->mechs[1].leg_yaw = wrap_angle(p0ly);
        gs->mechs[1].torso_yaw = clampf(p0ty, -PI_F, PI_F);
        gs->mechs[1].heat = clampf(p0h, 0.0f, 140.0f);

        gs->mechs[0].pos = (Vec3){clampf(p1x, -ARENA_RADIUS, ARENA_RADIUS), clampf(p1y, -50.0f, 300.0f), clampf(p1z, -ARENA_RADIUS, ARENA_RADIUS)};
        gs->mechs[0].leg_yaw = wrap_angle(p1ly);
        gs->mechs[0].torso_yaw = clampf(p1ty, -PI_F, PI_F);
        gs->mechs[0].heat = clampf(p1h, 0.0f, 140.0f);
    }
    gs->game_over = (go != 0);
    gs->victory   = (vic != 0);
    return true;
}

int net_encode_input(const InputState *in, char *buf, size_t buf_sz) {
    unsigned fm = 0;
    for (int i = 0; i < 4; i++) if (in->fire_group[i]) fm |= (1u << i);
    if (in->fire_alpha) fm |= (1u << 4);
    if (in->jump)       fm |= (1u << 5);
    return snprintf(buf, buf_sz, "I %.2f %.2f %.3f %.3f %u\n",
                    in->throttle_delta, in->turn, in->torso_yaw_delta, in->pitch_delta, fm);
}

bool net_decode_input(const char *line, InputState *out) {
    if (!line || line[0] != 'I') return false;
    float td, tr, ty, pd;
    unsigned fm = 0;
    if (sscanf(line, "I %f %f %f %f %u", &td, &tr, &ty, &pd, &fm) != 5) return false;
    if (!isfinite(td) || !isfinite(tr) || !isfinite(ty) || !isfinite(pd)) return false;
    memset(out, 0, sizeof(*out));
    out->camera_set      = -1;
    out->throttle_delta  = clampf(td, -1.0f, 1.0f);
    out->turn            = clampf(tr, -1.0f, 1.0f);
    out->torso_yaw_delta = clampf(ty, -0.5f, 0.5f);
    out->pitch_delta     = clampf(pd, -0.5f, 0.5f);
    for (int i = 0; i < 4; i++) out->fire_group[i] = ((fm & (1u << i)) != 0);
    out->fire_alpha = ((fm & (1u << 4)) != 0);
    out->jump       = ((fm & (1u << 5)) != 0);
    return true;
}

static bool send_all_nonblock(int fd, const char *data, size_t len) {
    size_t sent = 0;
    int attempts = 0;
    while (sent < len && attempts < 4) {
        ssize_t w = send(fd, data + sent, len - sent, MSG_NOSIGNAL);
        if (w > 0) {
            sent += (size_t)w;
        } else if (w < 0) {
            if (errno == EINTR) { attempts++; continue; }
            if (errno == EAGAIN || errno == EWOULDBLOCK) return true;
            return false;
        } else {
            return false;
        }
    }
    return true;
}

void net_poll(NetContext *nc, GameState *gs, InputState *local_in, float dt) {
    if (nc->role == NET_NONE) return;
    gs->net_role = nc->role;

    /* Accept incoming peer if hosting/bridging */
    if ((nc->role == NET_HOST || nc->role == NET_BRIDGE) && nc->listen_fd >= 0 && nc->peer_fd < 0) {
        int cfd = accept(nc->listen_fd, NULL, NULL);
        if (cfd >= 0) {
            set_nonblock(cfd);
            nc->peer_fd    = cfd;
            nc->connecting = false;
            nc->connected  = true;
            reset_rx(nc);
            snprintf(nc->status, sizeof(nc->status), "PEER CONNECTED");
            if (gs->mech_count >= 2) {
                gs->mechs[1].is_remote = true;
            }
        }
    }

    /* Check pending async --join completion via SO_ERROR */
    if (nc->role == NET_JOIN && nc->peer_fd >= 0 && nc->connecting) {
        struct pollfd pfd;
        pfd.fd     = nc->peer_fd;
        pfd.events = POLLOUT | POLLERR | POLLHUP;
        pfd.revents = 0;
        int pr = poll(&pfd, 1, 0);
        if (pr > 0 && (pfd.revents & (POLLOUT | POLLERR | POLLHUP))) {
            int so_err = 0;
            socklen_t slen = sizeof(so_err);
            if (getsockopt(nc->peer_fd, SOL_SOCKET, SO_ERROR, &so_err, &slen) != 0 || so_err != 0) {
                drop_peer(nc, gs, "CONNECT FAILED");
            } else {
                nc->connecting = false;
                nc->connected  = true;
                snprintf(nc->status, sizeof(nc->status), "JOIN %.40s:%d", nc->bind_host, nc->port);
            }
        }
    }

    if (nc->peer_fd < 0) {
        gs->net_connected = false;
        snprintf(gs->net_status, sizeof(gs->net_status), "%s", nc->status);
        return;
    }

    if (nc->connecting) {
        gs->net_connected = false;
        snprintf(gs->net_status, sizeof(gs->net_status), "%s", nc->status);
        return;
    }

    /* Guard against stalled RX buffer without newline */
    if (nc->rx_len >= sizeof(nc->rx_buf) - 1) {
        reset_rx(nc);
    }

    /* Non-blocking RX */
    ssize_t r = recv(nc->peer_fd, nc->rx_buf + nc->rx_len, sizeof(nc->rx_buf) - 1 - nc->rx_len, 0);
    if (r > 0) {
        nc->connected = true;
        nc->rx_len += (size_t)r;
        nc->rx_buf[nc->rx_len] = '\0';

        bool got_rin = false;
        InputState latest_rin;
        memset(&latest_rin, 0, sizeof(latest_rin));
        latest_rin.camera_set = -1;

        char *nl = NULL;
        while ((nl = strchr(nc->rx_buf, '\n')) != NULL) {
            *nl = '\0';
            if (nc->role == NET_JOIN) {
                if (nc->rx_buf[0] == 'C') net_decode_ctf(nc->rx_buf, gs);
                else net_decode_state(nc->rx_buf, gs);
            } else {
                InputState tmp;
                if (net_decode_input(nc->rx_buf, &tmp)) {
                    /* Keep latest continuous axes, OR fire/jump flags across burst packets */
                    bool prev_fire[MAX_WEAPONS];
                    for (int w = 0; w < MAX_WEAPONS; w++) prev_fire[w] = latest_rin.fire_group[w];
                    bool prev_alpha = latest_rin.fire_alpha;
                    bool prev_jump  = latest_rin.jump;
                    latest_rin = tmp;
                    if (got_rin) {
                        for (int w = 0; w < MAX_WEAPONS; w++) latest_rin.fire_group[w] |= prev_fire[w];
                        latest_rin.fire_alpha |= prev_alpha;
                        latest_rin.jump       |= prev_jump;
                    }
                    got_rin = true;
                }
            }
            size_t rest = nc->rx_len - (size_t)(nl - nc->rx_buf) - 1;
            memmove(nc->rx_buf, nl + 1, rest);
            nc->rx_len = rest;
            nc->rx_buf[nc->rx_len] = '\0';
        }

        if (got_rin && (nc->role == NET_HOST || nc->role == NET_BRIDGE)) {
            gs->remote_in     = latest_rin;
            gs->has_remote_in = true;
        }
    } else if (r == 0) {
        drop_peer(nc, gs, "PEER DISCONNECTED");
    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        drop_peer(nc, gs, "PEER DISCONNECTED");
    }

    /* Throttled TX at 20 Hz */
    nc->tx_accum += dt;
    if (nc->peer_fd >= 0 && nc->connected && nc->tx_accum >= 0.05f) {
        nc->tx_accum = 0.0f;
        char tx[2048];
        int len;
        if (nc->role == NET_JOIN) {
            len = net_encode_input(local_in, tx, sizeof(tx));
        } else if (gs->mode == MODE_CTF) {
            len = net_encode_ctf(gs, tx, sizeof(tx));
        } else {
            len = net_encode_state(gs, tx, sizeof(tx));
        }
        if (len > 0 && (size_t)len < sizeof(tx)) {
            if (!send_all_nonblock(nc->peer_fd, tx, (size_t)len)) {
                drop_peer(nc, gs, "PEER DISCONNECTED");
            }
        }
    }

    gs->net_connected = nc->connected;
    snprintf(gs->net_status, sizeof(gs->net_status), "%s", nc->status);
}


/* ---------- v1.1 CTF snapshot (host -> joiner), line "C ..." ---------- */

static int ctf_slot_for_joiner(int host_idx) {
    if (host_idx == 0) return 1;
    if (host_idx == 1) return 0;
    return host_idx;
}

int net_encode_ctf(const GameState *gs, char *buf, size_t buf_sz) {
    size_t off = 0;
    int n = snprintf(buf, buf_sz, "C %d %d %d %d %d", gs->mech_count,
                     gs->ctf_score[0], gs->ctf_score[1], gs->ctf_winner, gs->ctf_caps_to_win);
    if (n < 0 || (size_t)n >= buf_sz) return -1;
    off = (size_t)n;
    for (int i = 0; i < gs->mech_count && i < MAX_MECHS; i++) {
        const Mech *m = &gs->mechs[i];
        n = snprintf(buf + off, buf_sz - off, " %.2f %.2f %.2f %.3f %.3f %.3f %d %d %.1f",
                     m->pos.x, m->pos.y, m->pos.z, m->leg_yaw, m->torso_yaw, m->pitch,
                     m->alive ? 1 : 0, m->team, sim_mech_armor_pct(m) * 100.0f);
        if (n < 0 || (size_t)n >= buf_sz - off) return -1;
        off += (size_t)n;
    }
    for (int t = 0; t < 2; t++) {
        int c = gs->ctf_carrier[t];
        n = snprintf(buf + off, buf_sz - off, " %d %d %.2f %.2f %.1f",
                     gs->ctf_flag_state[t], c, gs->ctf_flag_pos[t].x, gs->ctf_flag_pos[t].z,
                     gs->ctf_drop_timer[t]);
        if (n < 0 || (size_t)n >= buf_sz - off) return -1;
        off += (size_t)n;
    }
    n = snprintf(buf + off, buf_sz - off, "\n");
    if (n < 0 || (size_t)n >= buf_sz - off) return -1;
    return (int)(off + (size_t)n);
}

bool net_decode_ctf(const char *line, GameState *gs) {
    if (!line || line[0] != 'C' || gs->mode != MODE_CTF) return false;
    const char *p = line + 1;
    int count = 0, sb = 0, sr = 0, winner = -1, caps = 3;
    if (sscanf(p, "%d %d %d %d %d", &count, &sb, &sr, &winner, &caps) != 5) return false;
    if (count < 2 || count > MAX_MECHS) return false;
    /* advance past 5 ints */
    for (int k = 0; k < 5; k++) {
        while (*p == ' ') p++;
        while (*p && *p != ' ') p++;
    }
    bool joiner = (gs->net_role == NET_JOIN);
    for (int i = 0; i < count; i++) {
        float x, y, z, ly, ty, pi, arm;
        int alive, team;
        int used = 0;
        if (sscanf(p, " %f %f %f %f %f %f %d %d %f%n", &x, &y, &z, &ly, &ty, &pi, &alive, &team, &arm, &used) != 9) return false;
        if (!isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(ly) || !isfinite(ty) || !isfinite(pi) || !isfinite(arm)) return false;
        p += used;
        int slot = joiner ? ctf_slot_for_joiner(i) : i;
        if (slot < gs->mech_count) {
            Mech *m = &gs->mechs[slot];
            m->pos = (Vec3){ clampf(x, -ARENA_RADIUS, ARENA_RADIUS), clampf(y, -50.0f, 300.0f), clampf(z, -ARENA_RADIUS, ARENA_RADIUS) };
            m->leg_yaw = wrap_angle(ly);
            m->torso_yaw = clampf(ty, -PI_F, PI_F);
            m->pitch = clampf(pi, -1.0f, 1.0f);
            m->alive = (alive != 0);
            if (team == 0 || team == 1) m->team = team;
        }
    }
    gs->ctf_score[0] = sb < 0 ? 0 : sb;
    gs->ctf_score[1] = sr < 0 ? 0 : sr;
    gs->ctf_winner = (winner == 0 || winner == 1) ? winner : -1;
    if (caps >= 1 && caps <= 99) gs->ctf_caps_to_win = caps;
    for (int t = 0; t < 2; t++) {
        int st, c;
        float fx, fz, dtm;
        int used = 0;
        if (sscanf(p, " %d %d %f %f %f%n", &st, &c, &fx, &fz, &dtm, &used) != 5) return false;
        if (!isfinite(fx) || !isfinite(fz) || !isfinite(dtm)) return false;
        p += used;
        gs->ctf_flag_state[t] = (st >= FLAG_HOME && st <= FLAG_DROPPED) ? st : FLAG_HOME;
        if (c >= 0 && c < MAX_MECHS) gs->ctf_carrier[t] = joiner ? ctf_slot_for_joiner(c) : c;
        else gs->ctf_carrier[t] = -1;
        gs->ctf_flag_pos[t].x = fx;
        gs->ctf_flag_pos[t].z = fz;
        gs->ctf_drop_timer[t] = dtm;
    }
    if (gs->ctf_winner >= 0) {
        gs->game_over = true;
        gs->victory = (gs->ctf_winner == gs->ctf_local_team);
    }
    return true;
}
