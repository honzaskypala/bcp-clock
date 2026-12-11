// TC002 update.img ("ZKSWEV1.0") container: the format the stock firmware flashes the res partition from
// (c) 2025 Honza Skýpala
// WTFPL license applies

// Package updateimg packs a SquashFS image into the TC002's update.img container and checks such files.
//
// Layout, as the stock firmware's own image on /mnt/storage shows it: a 572-byte header (magic and device
// fields, header size at 0x18, payload length at 0x1C, the payload's first 16 bytes at 0x20, CRC32 of the
// header's first 0x238 bytes at 0x238), then the payload: the SquashFS image padded to 4 KiB whose first
// 16 bytes are replaced by the MD5 of the padded image. New images take every other header byte from a
// template, the update.img of the same clock.
package updateimg

import (
	"bytes"
	"crypto/md5"
	"encoding/binary"
	"errors"
	"fmt"
	"hash/crc32"
)

const (
	headerSize   = 0x23C
	sizeField    = 0x18
	lengthField  = 0x1C
	movedBytes   = 0x20 // the payload's first 16 bytes
	crcField     = 0x238
	payloadAlign = 4096
)

var magic = []byte("ZKSWEV1.0")

// Unpack checks an update.img and returns its SquashFS image (padded to 4 KiB).
func Unpack(img []byte) ([]byte, error) {
	if len(img) < headerSize || !bytes.HasPrefix(img, magic) {
		return nil, errors.New("not a ZKSWEV1.0 update image")
	}
	if size := binary.LittleEndian.Uint32(img[sizeField:]); size != headerSize {
		return nil, fmt.Errorf("header size %#x, expected %#x", size, headerSize)
	}
	if crc := crc32.ChecksumIEEE(img[:crcField]); crc != binary.LittleEndian.Uint32(img[crcField:]) {
		return nil, errors.New("header CRC32 mismatch")
	}
	length := binary.LittleEndian.Uint32(img[lengthField:])
	if uint64(len(img)) != headerSize+uint64(length) {
		return nil, fmt.Errorf("payload length %d, file has %d", length, len(img)-headerSize)
	}
	payload := img[headerSize:]
	if len(payload) < 16 || len(payload)%payloadAlign != 0 {
		return nil, fmt.Errorf("payload of %d bytes is not padded to 4 KiB", len(payload))
	}
	sq := make([]byte, len(payload))
	copy(sq, img[movedBytes:movedBytes+16])
	copy(sq[16:], payload[16:])
	if sum := md5.Sum(sq); !bytes.Equal(sum[:], payload[:16]) {
		return nil, errors.New("payload MD5 mismatch")
	}
	return sq, nil
}

// Pack builds an update.img with the header of template (a valid update.img) around a SquashFS image.
func Pack(template, squashfs []byte) ([]byte, error) {
	if _, err := Unpack(template); err != nil {
		return nil, fmt.Errorf("template: %w", err)
	}
	if !bytes.HasPrefix(squashfs, []byte("hsqs")) {
		return nil, errors.New("payload is not a SquashFS image")
	}
	sq := squashfs
	if pad := len(sq) % payloadAlign; pad != 0 {
		sq = append(append([]byte{}, sq...), make([]byte, payloadAlign-pad)...)
	}
	img := make([]byte, headerSize+len(sq))
	copy(img, template[:headerSize])
	binary.LittleEndian.PutUint32(img[lengthField:], uint32(len(sq)))
	copy(img[movedBytes:movedBytes+16], sq[:16])
	sum := md5.Sum(sq)
	copy(img[headerSize:], sum[:])
	copy(img[headerSize+16:], sq[16:])
	binary.LittleEndian.PutUint32(img[crcField:], crc32.ChecksumIEEE(img[:crcField]))
	return img, nil
}
