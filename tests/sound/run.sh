cd /tmp/snd; C=/root/kit/cabkit/bin/nes_vert_libretro.so; Q="qemu-arm-static -L /usr/arm-linux-gnueabihf"; g=$1; m=$2; N=$3; NP=$(find /usr/lib -name nestopia_libretro.so | head -1)
$Q ./harm $C $g.nes $N $m o-$g-$m-old & $Q -E APULOG=/tmp/snd/l-$g-$m.log -E LD_PRELOAD=/tmp/snd/shim.so ./harm $C $g.nes $N $m o-$g-$m-new & wait
python3 mkrom.py l-$g-$m.log t-$g-$m.nes && ./hpc $NP t-$g-$m.nes $((N+20)) 0 o-$g-$m-ref
