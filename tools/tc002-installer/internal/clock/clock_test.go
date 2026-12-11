// Tests of the parts of the clock operations that need no clock
// (c) 2025 Honza Skýpala
// WTFPL license applies

package clock

import "testing"

func TestFreeKiB(t *testing.T) {
	df := "Filesystem           1024-blocks    Used Available Use% Mounted on\nmtd:data                  8192       804      7388  10% /data\n"
	if free, err := freeKiB(df); err != nil || free != 7388 {
		t.Fatalf("free %d, %v", free, err)
	}
	if _, err := freeKiB("df: /data: No such file or directory"); err == nil {
		t.Fatal("bad output accepted")
	}
}
