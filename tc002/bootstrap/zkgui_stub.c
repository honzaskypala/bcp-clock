// Link-time stand-in for the stock /res/lib/libzkgui.so (TC002), never installed on the device
// (c) 2025 Honza Skýpala
// WTFPL license applies
//
// Built with the soname "/res/lib/libzkgui.so": linking libbcpboot.so against it records that absolute path
// as DT_NEEDED, so the device always loads the stock UI from /res (LD_LIBRARY_PATH starts with /tmp).

void bcpZkguiStub(void) {
}
