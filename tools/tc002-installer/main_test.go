// Tests of the installer's dialogue helpers
// (c) 2025 Honza Skýpala
// WTFPL license applies

package main

import (
	"testing"

	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/discover"
)

// searchClocks scans once more only when the first round finds nothing and the network is reachable.
func TestSearchClocks(t *testing.T) {
	clock := []discover.Found{{IP: "192.168.1.2"}}
	cases := []struct {
		name          string
		rounds        [][]discover.Found
		err           error
		scans, clocks int
	}{
		{"found at once", [][]discover.Found{clock}, nil, 1, 1},
		{"found in the second round", [][]discover.Found{nil, clock}, nil, 2, 1},
		{"no clock", [][]discover.Found{nil, nil}, nil, 2, 0},
		{"no route", [][]discover.Found{nil}, discover.ErrNoRoute, 1, 0},
	}
	for _, c := range cases {
		scans := 0
		found, err := searchClocks(func() ([]discover.Found, error) {
			scans++
			return c.rounds[scans-1], c.err
		}, 0)
		if scans != c.scans || len(found) != c.clocks || err != c.err {
			t.Errorf("%s: %d scans, %d clocks, error %v", c.name, scans, len(found), err)
		}
	}
}
