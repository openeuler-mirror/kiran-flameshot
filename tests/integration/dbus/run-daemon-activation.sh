#!/usr/bin/env bash
# Copyright (C) 2026 KylinSec Co., Ltd.
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

# 常驻实例冷启动与阻塞调用的端到端检查（私有会话总线）。
#
# 用法：
#   run-daemon-activation.sh <kiran-flameshot> <kfs-fake-daemon> <mode> <workdir>
#
# mode：
#   activation          可激活：冷启动与已运行两条路径都送达
#   unavailable         Exec 不存在：激活失败、error reply、退出码 0
#   slow                替身延迟注册 300ms：客户端在超时内等到成功
#   client-timeout      替身收到调用后不回复：客户端等到自己的超时，得到 NoReply
#   activation-timeout  总线激活超时 500ms 小于替身注册延迟：error reply、退出码 0
#
# 编排与断言放在 shell 里：起进程、设环境、比日志都是 shell 的强项；
# 需要「在进程内注册 D-Bus 对象」的部分由 C++ 替身负责。
#
# 注意 HOME / XDG_DATA_DIRS 必须设在 dbus-run-session 上：dbus-daemon 只继承
# 它的环境，.service 目录要在总线启动时就能看到。

set -euo pipefail

usage()
{
    echo "usage: $0 <kiran-flameshot> <kfs-fake-daemon> <mode> <workdir>" >&2
    exit 2
}

die()
{
    echo "FAIL: $*" >&2
    for f in "$WORK/first.out" "$WORK/first.err" \
             "$WORK/second.out" "$WORK/second.err" \
             "$WORK/daemon.log" "$CLI_LOG"; do
        [[ -f "$f" ]] || continue
        echo "--- $f ---" >&2
        tail -n 40 "$f" >&2 || true
    done
    exit 1
}

[[ $# -eq 4 ]] || usage
CLI=$1
FAKE_DAEMON=$2
MODE=$3
WORK=$4
CLI_LOG="$WORK/home/.cache/kylinsec/kiran-flameshot/flameshot.log"

case "$MODE" in
    activation|unavailable|slow|client-timeout|activation-timeout) ;;
    *) usage ;;
esac

# 前半段：准备隔离的 HOME 与 .service 目录，然后把自己放进私有总线再跑一次。
if [[ "${KFS_INSIDE_BUS:-0}" != "1" ]]; then
    command -v dbus-run-session >/dev/null 2>&1 || die "缺少 dbus-run-session"
    [[ -x "$CLI" ]] || die "CLI 不存在或不可执行: $CLI"
    [[ -x "$FAKE_DAEMON" ]] || die "替身不存在或不可执行: $FAKE_DAEMON"

    rm -rf "$WORK"
    mkdir -p "$WORK/home/.config/Dharkael" "$WORK/data/dbus-1/services"

    # 关闭桌面通知：失败场景避免在私有总线上顺带激活系统里的通知服务。
    printf '[General]\nshowDesktopNotification=false\n' \
        >"$WORK/home/.config/Dharkael/kiran-flameshot.ini"

    fake_args="--log $WORK/daemon.log"
    case "$MODE" in
        activation)
            exec_line="$FAKE_DAEMON $fake_args"
            ;;
        slow)
            exec_line="$FAKE_DAEMON $fake_args --delay-register 300"
            ;;
        client-timeout)
            exec_line="$FAKE_DAEMON $fake_args --no-reply 5000"
            ;;
        activation-timeout)
            exec_line="$FAKE_DAEMON $fake_args --delay-register 3000"
            ;;
        unavailable)
            # service 文件存在但 Exec 不存在：阻塞调用触发激活时总线会失败并回 error reply。
            exec_line="/nonexistent/kfs-activation-probe"
            ;;
    esac
    printf '[D-BUS Service]\nName=org.dharkael.Flameshot\nExec=%s\n' "$exec_line" \
        >"$WORK/data/dbus-1/services/org.dharkael.Flameshot.service"

    script=$0
    [[ $script == /* ]] || script=$(pwd)/$script

    if [[ "$MODE" == "activation-timeout" || "$MODE" == "client-timeout" ]]; then
        limit_xml='<limit name="service_start_timeout">500</limit>'
        if [[ "$MODE" == "client-timeout" ]]; then
            # 仅收紧私有总线 reply_timeout，不修改生产 CLI 超时逻辑。
            limit_xml='<limit name="reply_timeout">500</limit>'
        fi
        cat >"$WORK/bus.conf" <<BUSCONF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:tmpdir=/tmp</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
  $limit_xml
  <standard_session_servicedirs/>
</busconfig>
BUSCONF
        KFS_INSIDE_BUS=1 HOME="$WORK/home" XDG_DATA_DIRS="$WORK/data" \
            exec dbus-run-session --config-file="$WORK/bus.conf" -- "$script" "$@"
    fi

    KFS_INSIDE_BUS=1 HOME="$WORK/home" XDG_DATA_DIRS="$WORK/data" \
        exec dbus-run-session -- "$script" "$@"
fi

# 后半段：总线已就绪，跑两次 CLI 并收集退出码与输出。
run_cli()
{
    local name=$1
    shift
    local rc=0
    "$CLI" "$@" >"$WORK/$name.out" 2>"$WORK/$name.err" || rc=$?
    echo "$rc" >"$WORK/$name.rc"
}

run_cli first config --autostart true
sleep 0.5
run_cli second config --autostart true
sleep 0.5

for name in first second; do
    rc=$(cat "$WORK/$name.rc")
    [[ $rc == "0" ]] || die "$name: 退出码必须为 0，实际 $rc"
    [[ ! -s "$WORK/$name.out" ]] || die "$name: config 不应写 stdout"
done

[[ -f "$CLI_LOG" ]] || die "CLI 未生成 klog 日志: $CLI_LOG"

# 阻塞调用成功/失败的稳定断言：只用 key=value 子串，不依赖 QDebug 的引号格式。
succeeded=$(grep -c 'cli: resident call succeeded' "$CLI_LOG" || true)
not_confirmed=$(grep -c 'cli: resident call not confirmed' "$CLI_LOG" || true)
failed=$(grep -c 'cli: resident call failed' "$CLI_LOG" || true)
cli_calls=$(grep -c 'method=autostartEnabled' "$CLI_LOG" || true)

case "$MODE" in
    activation|slow)
        [[ -f "$WORK/daemon.log" ]] || die "替身实例没有被拉起，说明阻塞调用未触发总线激活"
        started=$(grep -c '^started$' "$WORK/daemon.log" || true)
        [[ $started -eq 1 ]] || die "替身应只启动一次，实际 $started 次"
        delivered=$(grep -c '^autostart 1$' "$WORK/daemon.log" || true)
        [[ $delivered -eq 2 ]] || die "autostartEnabled(true) 应送达 2 次，实际 $delivered 次"
        [[ $succeeded -ge 2 ]] || die "应有至少 2 次成功记录，实际 $succeeded 次"
        [[ $not_confirmed -eq 0 ]] || die "送达成功时不应出现未确认记录"
        [[ $failed -eq 0 ]] || die "送达成功时不应出现失败记录"
        [[ $cli_calls -eq 2 ]] || die "CLI 应发出 2 次 autostartEnabled 调用，实际 $cli_calls 次"
        echo "PASS: $MODE（冷启动与已运行各送达一次）"
        ;;
    client-timeout)
        [[ -f "$WORK/daemon.log" ]] || die "替身实例没有被拉起"
        delivered=$(grep -c '^autostart 1$' "$WORK/daemon.log" || true)
        [[ $delivered -eq 2 ]] || die "autostartEnabled(true) 应送达 2 次，实际 $delivered 次"
        [[ $not_confirmed -ge 1 ]] || die "客户端等待超时应记录未确认分类"
        [[ $failed -eq 0 ]] || die "等待超时不应归入普通失败"
        grep -q 'method=autostartEnabled' "$CLI_LOG" || die "缺少 autostartEnabled 调用记录"
        grep -q 'error=org.freedesktop.DBus.Error.NoReply' "$CLI_LOG" \
            || die "未确认记录应保留原始错误名 NoReply"
        echo "PASS: client-timeout（NoReply 归类为未确认，退出码 0）"
        ;;
    activation-timeout)
        [[ $failed -ge 1 ]] || die "激活超时应记录失败分类"
        [[ $not_confirmed -eq 0 ]] || die "激活超时不应归入等待未确认"
        grep -q 'error=org.freedesktop.DBus.Error' "$CLI_LOG" \
            || die "失败记录应保留原始错误名"
        echo "PASS: activation-timeout（激活超时归入 error reply，退出码 0）"
        ;;
    unavailable)
        [[ ! -e "$WORK/daemon.log" ]] || die "不可激活时不应有实例被拉起"
        [[ $failed -ge 1 ]] || die "CLI 日志缺少阻塞调用失败记录"
        grep -q 'Spawn.ExecFailed' "$CLI_LOG" || die "CLI 日志缺少激活失败的错误名"
        [[ $succeeded -eq 0 ]] || die "激活失败时不应报告成功"
        echo "PASS: unavailable（error reply + 退出码 0）"
        ;;
esac
