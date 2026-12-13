// Finds TC002 clocks on the local network: every host of the local subnets that runs the stock firmware
// with adb (port 5555) open, or AWTRIX NG (HTTP)
// (c) 2025 Honza Skýpala
// WTFPL license applies

// Package discover scans the local IPv4 subnets and keeps the hosts that are a TC002: AWTRIX NG says so
// over HTTP, a clock with the stock firmware in the banner of its adbd.
package discover

import (
	"encoding/binary"
	"errors"
	"net"
	"sort"
	"strings"
	"sync"
	"syscall"
	"time"

	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/awtrix"
	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/clock"
)

const (
	maxHosts    = 1024 // larger subnets: only the /24 around our own address
	parallel    = 128
	dialTimeout = 700 * time.Millisecond
	httpTimeout = 3 * time.Second // of a host with port 80 open
)

// ErrNoRoute means every connection failed with "no route to host": on macOS the usual cause is a
// denied Local Network permission.
var ErrNoRoute = errors.New("no route to any host of the local network")

// Subnets lists the hosts to scan: the subnets of the active, private IPv4 interfaces.
func Subnets() ([]net.IP, error) {
	ifaces, err := net.Interfaces()
	if err != nil {
		return nil, err
	}
	seen := map[string]bool{}
	var hosts []net.IP
	for _, iface := range ifaces {
		if iface.Flags&net.FlagUp == 0 || iface.Flags&net.FlagLoopback != 0 || iface.Flags&net.FlagPointToPoint != 0 {
			continue
		}
		addrs, err := iface.Addrs()
		if err != nil {
			continue
		}
		for _, a := range addrs {
			ipnet, ok := a.(*net.IPNet)
			if !ok || ipnet.IP.To4() == nil || !ipnet.IP.IsPrivate() {
				continue
			}
			for _, h := range hostsOf(ipnet) {
				if !seen[h.String()] {
					seen[h.String()] = true
					hosts = append(hosts, h)
				}
			}
		}
	}
	return hosts, nil
}

// hostsOf returns the host addresses of a subnet except our own, or of the /24 around it if larger.
func hostsOf(n *net.IPNet) []net.IP {
	own := n.IP.To4()
	ones, bits := n.Mask.Size()
	if bits != 32 || ones > 30 {
		return nil
	}
	if 1<<(32-ones) > maxHosts {
		ones = 24
	}
	mask := net.CIDRMask(ones, 32)
	base := binary.BigEndian.Uint32(own.Mask(mask))
	size := uint32(1) << (32 - ones)
	var out []net.IP
	for i := uint32(1); i < size-1; i++ {
		ip := make(net.IP, 4)
		binary.BigEndian.PutUint32(ip, base+i)
		if !ip.Equal(own) {
			out = append(out, ip)
		}
	}
	return out
}

// Found is a TC002 found on the network.
type Found struct {
	IP       string
	Firmware string // empty if the HTTP API did not answer, or AWTRIX NG asks for a login
	Awtrix   bool   // runs AWTRIX NG; behind a web login it may also be another AWTRIX NG device
}

// Scan probes the hosts and returns the TC002 clocks among them, sorted by address. progress, if not
// nil, is called after each host.
func Scan(hosts []net.IP, progress func(done, total int)) ([]Found, error) {
	var (
		mu      sync.Mutex
		found   []Found
		done    int
		noRoute int
		wg      sync.WaitGroup
	)
	jobs := make(chan net.IP)
	for w := 0; w < parallel; w++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for ip := range jobs {
				f := probeAwtrix(ip.String())
				conn, err := net.DialTimeout("tcp", net.JoinHostPort(ip.String(), "5555"), dialTimeout)
				isNoRoute := errors.Is(err, syscall.EHOSTUNREACH)
				if err == nil {
					conn.Close()
					if f == nil {
						f = probe(ip.String())
					}
				}
				mu.Lock()
				done++
				if isNoRoute {
					noRoute++
				}
				if f != nil {
					found = append(found, *f)
				}
				if progress != nil {
					progress(done, len(hosts))
				}
				mu.Unlock()
			}
		}()
	}
	for _, ip := range hosts {
		jobs <- ip
	}
	close(jobs)
	wg.Wait()
	sort.Slice(found, func(i, j int) bool {
		return binary.BigEndian.Uint32(net.ParseIP(found[i].IP).To4()) < binary.BigEndian.Uint32(net.ParseIP(found[j].IP).To4())
	})
	if len(found) == 0 && len(hosts) > 0 && noRoute == len(hosts) {
		return nil, ErrNoRoute
	}
	return found, nil
}

// probe checks that adbd at ip is a TC002 and asks its HTTP API for the firmware version.
func probe(ip string) *Found {
	k, err := clock.Connect(ip)
	if err != nil {
		return nil
	}
	k.Close()
	fw, _ := clock.Firmware(ip)
	return &Found{IP: ip, Firmware: strings.TrimSpace(fw)}
}

// probeAwtrix returns the host if it is a TC002 with AWTRIX NG, or an AWTRIX NG that asks for its login.
func probeAwtrix(ip string) *Found {
	conn, err := net.DialTimeout("tcp", net.JoinHostPort(ip, "80"), dialTimeout)
	if err != nil {
		return nil
	}
	conn.Close()
	d, err := awtrix.New(ip, httpTimeout).Device()
	switch {
	case errors.Is(err, awtrix.ErrLogin):
		return &Found{IP: ip, Awtrix: true}
	case err == nil && d.BoardType == awtrix.BoardTC002:
		return &Found{IP: ip, Firmware: d.Version, Awtrix: true}
	}
	return nil
}
