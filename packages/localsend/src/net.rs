//! The local network: on which links others can be, and who counts as local.

use crate::wire::GROUP;
use socket2::{Domain, InterfaceIndexOrAddress, Protocol, Socket, Type};
use std::io;
use std::net::{IpAddr, Ipv4Addr, SocketAddr, SocketAddrV4};
use std::os::fd::{AsRawFd, FromRawFd, OwnedFd};
use std::time::Duration;
use tokio::io::unix::AsyncFd;

#[derive(Clone, Debug, PartialEq)]
pub struct Link {
    pub index: u32,
    pub ip: Ipv4Addr,
    pub bits: u32,
}

/// Addresses that are only used inside of a network, and this computer itself. Nobody else is answered.
pub fn local(ip: IpAddr) -> bool {
    match ip.to_canonical() {
        IpAddr::V4(ip) => ip.is_private() || ip.is_link_local() || ip.is_loopback(),
        IpAddr::V6(ip) => ip.is_unique_local() || ip.is_unicast_link_local() || ip.is_loopback(),
    }
}

/// The links that lead to other devices: not those to machines and containers in here, and no tunnels.
pub fn links() -> Vec<Link> {
    const INSIDE: [&str; 11] = ["docker", "br-", "virbr", "veth", "podman", "waydroid", "lxcbr", "tun", "tap", "wg", "tailscale"];
    let mut found = Vec::new();
    let mut first: *mut libc::ifaddrs = std::ptr::null_mut();
    // SAFETY: getifaddrs fills a list that stays valid until freeifaddrs; every pointer is checked before it is read.
    unsafe {
        if libc::getifaddrs(&mut first) != 0 {
            return found;
        }
        let mut next = first;
        while let Some(one) = next.as_ref() {
            next = one.ifa_next;
            let wanted = (libc::IFF_UP | libc::IFF_RUNNING | libc::IFF_MULTICAST) as u32;
            if one.ifa_addr.is_null() || one.ifa_netmask.is_null() || i32::from((*one.ifa_addr).sa_family) != libc::AF_INET || one.ifa_flags & wanted != wanted {
                continue;
            }
            let name = std::ffi::CStr::from_ptr(one.ifa_name);
            let ip = |at: *const libc::sockaddr| Ipv4Addr::from(u32::from_be((*at.cast::<libc::sockaddr_in>()).sin_addr.s_addr));
            let link = Link { index: libc::if_nametoindex(name.as_ptr()), ip: ip(one.ifa_addr), bits: u32::from(ip(one.ifa_netmask)).count_ones() };
            if link.index != 0 && !link.ip.is_loopback() && local(link.ip.into()) && !INSIDE.iter().any(|inside| name.to_string_lossy().starts_with(inside)) {
                found.push(link);
            }
        }
        libc::freeifaddrs(first);
    }
    found
}

/// The addresses around `link`, at most 254 of them, without its own.
pub fn around(link: &Link) -> impl Iterator<Item = Ipv4Addr> + use<> {
    let (own, bits) = (u32::from(link.ip), link.bits.clamp(24, 32));
    let count = 1u32 << (32 - bits);
    let base = own & !(count - 1);
    (1..count.saturating_sub(1)).map(move |n| base + n).filter(move |ip| *ip != own).map(Ipv4Addr::from)
}

/// The socket for announcements, in the group on every link. Another program with LocalSend may use the same port.
pub fn group(port: u16, links: &[Link]) -> io::Result<tokio::net::UdpSocket> {
    let socket = Socket::new(Domain::IPV4, Type::DGRAM, Some(Protocol::UDP))?;
    socket.set_reuse_address(true)?;
    socket.set_reuse_port(true)?;
    socket.set_multicast_ttl_v4(1)?;
    socket.set_nonblocking(true)?;
    socket.bind(&SocketAddr::from((Ipv4Addr::UNSPECIFIED, port)).into())?;
    for link in links {
        if let Err(error) = socket.join_multicast_v4_n(&GROUP, &InterfaceIndexOrAddress::Index(link.index)) {
            eprintln!("no announcements on link {}: {error}", link.index);
        }
    }
    tokio::net::UdpSocket::from_std(socket.into())
}

/// Says `words` to the group on every link.
pub async fn announce(socket: &tokio::net::UdpSocket, port: u16, links: &[Link], words: &[u8]) {
    for link in links {
        if socket2::SockRef::from(socket).set_multicast_if_v4(&link.ip).is_ok() {
            let _ = socket.send_to(words, SocketAddrV4::new(GROUP, port)).await;
        }
    }
}

/// A connection that notices within half a minute that the other side is gone: also while nothing is said, and while it waits for an answer.
pub fn watched(stream: &tokio::net::TcpStream) -> io::Result<()> {
    let socket = socket2::SockRef::from(stream);
    socket.set_tcp_keepalive(&socket2::TcpKeepalive::new().with_time(Duration::from_secs(8)).with_interval(Duration::from_secs(4)).with_retries(4))?;
    socket.set_tcp_user_timeout(Some(Duration::from_secs(25)))?;
    stream.set_nodelay(true)
}

/// Tells when a link comes, goes or gets another address. The kernel says so; nothing is asked for again and again.
pub struct Changes(AsyncFd<OwnedFd>);

impl Changes {
    pub fn new() -> io::Result<Changes> {
        // SAFETY: a new socket that nobody else has and that is not replaced, and an address structure of the right size, zero where
        // nothing is set.
        unsafe {
            let raw = libc::socket(libc::AF_NETLINK, libc::SOCK_RAW | libc::SOCK_CLOEXEC | libc::SOCK_NONBLOCK, libc::NETLINK_ROUTE);
            if raw < 0 {
                return Err(io::Error::last_os_error());
            }
            let socket = OwnedFd::from_raw_fd(raw);
            let mut at: libc::sockaddr_nl = std::mem::zeroed();
            at.nl_family = libc::AF_NETLINK as libc::sa_family_t;
            at.nl_groups = (libc::RTMGRP_LINK | libc::RTMGRP_IPV4_IFADDR) as u32;
            if libc::bind(raw, (&raw const at).cast(), size_of_val(&at) as libc::socklen_t) != 0 {
                return Err(io::Error::last_os_error());
            }
            Ok(Changes(AsyncFd::register(socket)?))
        }
    }

    /// Returns a moment after something changed: a new link says many things at once.
    pub async fn next(&self) {
        let Ok(mut ready) = self.0.readable().await else { return std::future::pending().await };
        tokio::time::sleep(Duration::from_millis(700)).await;
        let mut buffer = [0u8; 8192];
        // SAFETY: reads at most the size of the buffer from a socket that does not wait.
        while unsafe { libc::recv(self.0.as_raw_fd(), buffer.as_mut_ptr().cast(), buffer.len(), 0) } > 0 {}
        ready.clear_ready();
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn who_is_local() {
        for yes in ["192.168.1.9", "10.3.2.1", "172.16.0.9", "169.254.3.4", "127.0.0.1", "fe80::1", "fd00::3", "::1", "::ffff:192.168.1.2"] {
            assert!(local(yes.parse().unwrap()), "{yes}");
        }
        for no in ["8.8.8.8", "172.32.0.1", "100.64.0.1", "2001:db8::1", "0.0.0.0", "::ffff:8.8.8.8"] {
            assert!(!local(no.parse().unwrap()), "{no}");
        }
    }

    #[test]
    fn neighbours() {
        let link = |ip: &str, bits| Link { index: 1, ip: ip.parse().unwrap(), bits };
        let all: Vec<_> = around(&link("192.168.7.20", 24)).collect();
        assert_eq!((all.len(), all[0], all[252]), (253, Ipv4Addr::new(192, 168, 7, 1), Ipv4Addr::new(192, 168, 7, 254)));
        // Of a large network only what is next to this computer; of a small one only what belongs to it
        assert_eq!(around(&link("10.1.2.3", 8)).count(), 253);
        assert!(around(&link("10.1.2.3", 8)).all(|ip| ip.octets()[..3] == [10, 1, 2]));
        assert_eq!(around(&link("10.0.0.5", 30)).collect::<Vec<_>>(), [Ipv4Addr::new(10, 0, 0, 6)]);
        assert_eq!(around(&link("10.0.0.5", 32)).count(), 0);
        assert_eq!(around(&link("10.0.0.5", 31)).count(), 0);
    }
}
