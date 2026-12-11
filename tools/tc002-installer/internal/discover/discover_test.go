// Tests of the network scan: subnet enumeration, and with TC002_ADB_ADDR a scan that must find the clock
// (c) 2025 Honza Skýpala
// WTFPL license applies

package discover

import (
	"net"
	"os"
	"strings"
	"testing"
)

func TestHostsOf(t *testing.T) {
	_, n, _ := net.ParseCIDR("192.168.1.0/24")
	n.IP = net.ParseIP("192.168.1.155").To4()
	hosts := hostsOf(n)
	if len(hosts) != 253 || hosts[0].String() != "192.168.1.1" || hosts[252].String() != "192.168.1.254" {
		t.Fatalf("/24: %d hosts, %v … %v", len(hosts), hosts[0], hosts[len(hosts)-1])
	}
	for _, h := range hosts {
		if h.String() == "192.168.1.155" {
			t.Fatal("own address scanned")
		}
	}
	_, big, _ := net.ParseCIDR("10.0.0.0/8")
	big.IP = net.ParseIP("10.1.2.3").To4()
	hosts = hostsOf(big)
	if len(hosts) != 253 || hosts[0].String() != "10.1.2.1" {
		t.Fatalf("/8 limited to /24: %d hosts from %v", len(hosts), hosts[0])
	}
	_, n22, _ := net.ParseCIDR("172.16.4.0/22")
	n22.IP = net.ParseIP("172.16.5.10").To4()
	if hosts = hostsOf(n22); len(hosts) != 1021 {
		t.Fatalf("/22: %d hosts", len(hosts))
	}
}

// TestScanFindsClock scans the local subnets and expects the clock TC002_ADB_ADDR (ip:port) among the results.
func TestScanFindsClock(t *testing.T) {
	addr := os.Getenv("TC002_ADB_ADDR")
	if addr == "" {
		t.Skip("TC002_ADB_ADDR not set")
	}
	ip := strings.Split(addr, ":")[0]
	hosts, err := Subnets()
	if err != nil {
		t.Fatal(err)
	}
	found, err := Scan(hosts, nil)
	if err != nil {
		t.Fatal(err)
	}
	t.Logf("scanned %d hosts, found %+v", len(hosts), found)
	for _, f := range found {
		if f.IP == ip && f.Firmware != "" {
			return
		}
	}
	t.Fatalf("%s not found", ip)
}
