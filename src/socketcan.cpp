// SPDX-License-Identifier: MIT
#include "j1939/socketcan.hpp"

#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <system_error>

namespace j1939 {

SocketCan::SocketCan(const std::string& interface) {
    fd_ = ::socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd_ < 0) {
        throw std::system_error(errno, std::generic_category(), "socket(PF_CAN)");
    }
    ifreq ifr{};
    std::strncpy(ifr.ifr_name, interface.c_str(), IFNAMSIZ - 1);
    if (::ioctl(fd_, SIOCGIFINDEX, &ifr) < 0) {
        const int err = errno;
        ::close(fd_);
        throw std::system_error(err, std::generic_category(), "SIOCGIFINDEX " + interface);
    }
    sockaddr_can addr{};
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;
    if (::bind(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        const int err = errno;
        ::close(fd_);
        throw std::system_error(err, std::generic_category(), "bind " + interface);
    }
}

SocketCan::~SocketCan() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

bool SocketCan::send(const CanFrame& frame) {
    can_frame raw{};
    raw.can_id = (frame.id & CAN_EFF_MASK) | CAN_EFF_FLAG;
    raw.can_dlc = frame.dlc;
    std::memcpy(raw.data, frame.data.data(), frame.dlc);
    return ::write(fd_, &raw, sizeof(raw)) == static_cast<ssize_t>(sizeof(raw));
}

std::optional<CanFrame> SocketCan::receive(int timeout_ms) {
    pollfd pfd{fd_, POLLIN, 0};
    while (::poll(&pfd, 1, timeout_ms) > 0) {
        can_frame raw{};
        if (::read(fd_, &raw, sizeof(raw)) != static_cast<ssize_t>(sizeof(raw))) {
            return std::nullopt;
        }
        if ((raw.can_id & CAN_EFF_FLAG) == 0 || (raw.can_id & (CAN_RTR_FLAG | CAN_ERR_FLAG)) != 0) {
            continue;  // J1939 only uses extended data frames
        }
        CanFrame f;
        f.id = raw.can_id & CAN_EFF_MASK;
        f.dlc = static_cast<std::uint8_t>(raw.can_dlc > 8 ? 8 : raw.can_dlc);
        std::memcpy(f.data.data(), raw.data, f.dlc);
        return f;
    }
    return std::nullopt;
}

}  // namespace j1939
