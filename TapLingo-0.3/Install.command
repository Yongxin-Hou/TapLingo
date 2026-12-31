#!/bin/bash
# TapLingo 0.3.0 – build from the included source, sign locally and launch.
set -euo pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
cd -P -- "$(dirname "$0")"
fail() {
    printf '\n%s\n' "$1" >&2
    exit 1
}
if [ "$(uname -s)" != Darwin ]; then
    fail '请在 Mac 上运行此脚本。'
fi
version="$(sw_vers -productVersion)"
major="$(printf '%s' "$version" | cut -d . -f 1)"
minor="$(printf '%s' "$version" | cut -d . -f 2)"
if (( major < 15 || (major == 15 && minor < 2) )); then
    fail 'TapLingo 需要 macOS 15.2 或更新版本。'
fi
if ! xcode-select -p >/dev/null 2>&1 || ! xcrun --sdk macosx --find clang >/dev/null 2>&1; then
    fail '请在终端输入 xcode-select --install 安装 Apple 命令行工具，完成后再次运行。'
fi
if [ ! -f Sources/Main.m ] || [ ! -f Sources/UKPlayer.js ] || [ ! -f Info.plist ]; then
    fail '请先完整解压 TapLingo-0.3.zip，并让 Install.command 留在解压后的文件夹里。'
fi
dest="$HOME/Applications/TapLingo.app"
check_previous() {
    if [ -L "$dest" ]; then fail '发现同名链接，为保护现有文件，未更改它。'; fi
    if [ -e "$dest" ]; then
        old_id="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$dest/Contents/Info.plist" 2>/dev/null || true)"
        if [ "$old_id" != "local.taplingo.reader" ]; then
            fail "发现其他同名程序 $dest 。未改动该程序。"
        fi
        if pgrep -u "$(id -u)" -x TapLingo >/dev/null; then
            fail '请点屏幕顶部的波形图标，选「退出 TapLingo」，然后重新双击 Install.command。'
        fi
    fi
}
check_previous
printf '\nTapLingo  ·  三指英音\n\n[1/3] 正在本机编译…\n'
work="$(mktemp -d -t TapLingo)"
cleanup() {
    if [ -n "$work" ] && [ -d "$work" ]; then rm -rf -- "$work"; fi
}
trap cleanup EXIT
app="$work/TapLingo.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp Info.plist "$app/Contents/Info.plist"
cp Sources/UKPlayer.js "$app/Contents/Resources/UKPlayer.js"
plutil -lint "$app/Contents/Info.plist"
xcrun --sdk macosx clang -fobjc-arc -fblocks -fno-modules -O2 -mmacosx-version-min=15.2 \
    -Wno-deprecated-declarations Sources/Main.m -framework Cocoa -framework WebKit \
    -framework QuartzCore -framework ApplicationServices -framework AVFoundation \
    -framework AVFAudio -framework Carbon -framework Vision -framework ScreenCaptureKit \
    -framework CoreGraphics -framework CoreFoundation -o "$app/Contents/MacOS/TapLingo"
printf '[2/3] 本机签名、检查应用资源与取词逻辑…\n'
codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict "$app"
"$app/Contents/MacOS/TapLingo" --check
printf '[3/3] 安装到个人应用程序文件夹…\n'
mkdir -p "$HOME/Applications"
check_previous
backup=""
if [ -d "$dest" ]; then
    backups="$HOME/Library/Application Support/TapLingo/Backups"
    mkdir -p "$backups"
    backup="$(mktemp -d "$backups/version-XXXXXXXX")/TapLingo.app.saved"
    mv "$dest" "$backup"
    printf '旧版备份保存在 %s\n' "$backup"
fi
restore_previous() {
    if [ -n "$backup" ] && [ ! -e "$dest" ]; then
        mv "$backup" "$dest"
        printf '已恢复旧版。\n'
    fi
}
if ! mv -n "$app" "$dest" || [ -d "$app" ]; then
    restore_previous
    fail '未能安装新版，请检查上面的提示。'
fi
if ! codesign --verify --strict "$dest" || ! open "$dest"; then
    mv "$dest" "$work/Failed.app"
    restore_previous
    fail '新版校验或启动失败，未继续安装。'
fi
printf '已安装 TapLingo 0.3 到 %s\n' "$dest"
printf '请在欢迎页点「优先读黄色高亮」，允许录屏后在 Obsidian 试 apple garden river。\n'
