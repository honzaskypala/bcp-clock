// Tests of the update.img container: synthetic round trip, corruption, the clock's own image
// (c) 2025 Honza Skýpala
// WTFPL license applies

package updateimg

import (
	"bytes"
	"crypto/md5"
	"encoding/binary"
	"hash/crc32"
	"os"
	"testing"
)

// fakeTemplate is a minimal valid update.img around a 4 KiB payload.
func fakeTemplate() []byte {
	hdr := make([]byte, headerSize)
	copy(hdr, "ZKSWEV1.0-test-device")
	binary.LittleEndian.PutUint32(hdr[sizeField:], headerSize)
	sq := make([]byte, payloadAlign)
	copy(sq, "hsqs template")
	binary.LittleEndian.PutUint32(hdr[lengthField:], uint32(len(sq)))
	copy(hdr[movedBytes:], sq[:16])
	binary.LittleEndian.PutUint32(hdr[crcField:], crc32.ChecksumIEEE(hdr[:crcField]))
	sum := md5.Sum(sq)
	return append(append(hdr, sum[:]...), sq[16:]...)
}

func TestPackUnpack(t *testing.T) {
	sq := append([]byte("hsqs"), bytes.Repeat([]byte{7}, 10000)...)
	img, err := Pack(fakeTemplate(), sq)
	if err != nil {
		t.Fatal(err)
	}
	if len(img) != headerSize+3*payloadAlign {
		t.Fatalf("image of %d bytes", len(img))
	}
	if !bytes.Equal(img[:lengthField], fakeTemplate()[:lengthField]) {
		t.Fatal("header not taken from the template")
	}
	back, err := Unpack(img)
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(back[:len(sq)], sq) || !bytes.Equal(back[len(sq):], make([]byte, len(back)-len(sq))) {
		t.Fatal("payload changed")
	}
}

func TestUnpackRejectsCorruption(t *testing.T) {
	img, err := Pack(fakeTemplate(), append([]byte("hsqs"), make([]byte, 5000)...))
	if err != nil {
		t.Fatal(err)
	}
	for name, pos := range map[string]int{"header": 0x100, "moved bytes": movedBytes + 4, "payload": headerSize + 100} {
		bad := append([]byte{}, img...)
		bad[pos] ^= 1
		if _, err := Unpack(bad); err == nil {
			t.Errorf("corrupted %s accepted", name)
		}
	}
	if _, err := Unpack(img[:len(img)-1]); err == nil {
		t.Error("truncated image accepted")
	}
	if _, err := Pack(fakeTemplate(), []byte("not squashfs")); err == nil {
		t.Error("non-SquashFS payload accepted")
	}
}

// TestClockImage repacks the clock's own update.img (TC002_UPDATE_IMG) and expects identical bytes; with
// TC002_RES_DUMP and TC002_RES_IMG (an image packed from that dump by another tool) it packs the dump,
// trimmed to its used size, and compares with that image too.
func TestClockImage(t *testing.T) {
	path := os.Getenv("TC002_UPDATE_IMG")
	if path == "" {
		t.Skip("TC002_UPDATE_IMG not set")
	}
	tmpl, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	sq, err := Unpack(tmpl)
	if err != nil {
		t.Fatal(err)
	}
	again, err := Pack(tmpl, sq)
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(again, tmpl) {
		t.Fatal("repacked image differs from the clock's own")
	}
	dumpPath, refPath := os.Getenv("TC002_RES_DUMP"), os.Getenv("TC002_RES_IMG")
	if dumpPath == "" || refPath == "" {
		return
	}
	dump, err := os.ReadFile(dumpPath)
	if err != nil {
		t.Fatal(err)
	}
	ref, err := os.ReadFile(refPath)
	if err != nil {
		t.Fatal(err)
	}
	used := binary.LittleEndian.Uint64(dump[40:])
	img, err := Pack(tmpl, dump[:used])
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(img, ref) {
		t.Fatal("packed dump differs from the reference image")
	}
}
