#!/bin/sh
set -eu
cd "$(dirname "$0")"
app=.build/Talktle.app/Contents
mkdir -p "$app/MacOS" "$app/Resources"
clang++ -std=c++17 -Wall -Wextra native/test.cpp -o .build/test
.build/test
clang++ -std=c++17 -O2 -Wall -fobjc-arc native/mac.mm -framework AppKit -o "$app/MacOS/Talktle"
cp assets/talktle.png "$app/Resources/"
cat > "$app/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Talktle</string>
<key>CFBundleIdentifier</key><string>com.brokenmental.talktle</string>
<key>CFBundleName</key><string>Talktle</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSUIElement</key><true/>
</dict></plist>
PLIST
plutil -lint "$app/Info.plist"
