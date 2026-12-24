#!/bin/sh
# libdrm + Mesa 26 and an X server for them, into /usr/pkg/mesa26 only.
# Built as the user and installed as root's: root runs X from there.
# DESTDIR=/some/dir installs below that instead, for a test.
set -ex
W=$HOME/lenovo/mesa; D=$HOME/lenovo/amdgpu-port/userland; P=/usr/pkg/mesa26
R=${DESTDIR:-}; unset DESTDIR
export PATH=$W/bin:$PATH:/usr/pkg/bin:/usr/pkg/sbin:/sbin:/usr/sbin
cd $W; rm -f done; trap 'echo "exit $?" > $W/done' EXIT
mkdir -p bin; ln -sf /usr/pkg/bin/python3.13 bin/python3

# copy the files staged below $W/stage to $R$P, owned by root
put() {
	sudo -n mkdir -p $R$P
	(cd $W/stage$P && tar cf - .) > $W/stage.tar
	sudo -n tar xpf $W/stage.tar -C $R$P
	sudo -n chown -hR root:wheel $R$P
	rm -rf $W/stage $W/stage.tar
}

# The stamp says that everything is unpacked and patched.
if [ ! -f sources-ready ]; then
	rm -rf mesa-26.3.2 libdrm-2.4.134
	xz -dc mesa.tar.xz > mesa.tar & pid=$!
	xz -dc libdrm.tar.xz > libdrm.tar
	wait $pid
	tar xf libdrm.tar; tar xf mesa.tar; rm libdrm.tar mesa.tar
	(cd libdrm-2.4.134 && python3.13 -I $D/libdrm-bsd.py)
	cd mesa-26.3.2
	sed -i '1i\
#ifndef STN_UNDEF\
#define STN_UNDEF 0\
#endif' src/amd/common/ac_rtld.c
	python3.13 -I $D/mesa-netbsd.py
	cd ..
	touch sources-ready
fi
rm -rf stage
if [ ! -f $P/lib/pkgconfig/libdrm_amdgpu.pc ]; then
	cd libdrm-2.4.134
	meson setup build --prefix=$P -Damdgpu=enabled -Dradeon=disabled -Dintel=disabled \
	    -Dnouveau=disabled -Dvmwgfx=disabled -Dtests=false -Dman-pages=disabled \
	    -Dvalgrind=disabled -Dc_link_args=-Wl,-R$P/lib
	ninja -C build; DESTDIR=$W/stage ninja -C build install; cd ..
	(R=; put)
fi
export PKG_CONFIG_PATH=$P/lib/pkgconfig:/usr/X11R7/lib/pkgconfig:/usr/pkg/lib/pkgconfig
cd mesa-26.3.2
NB="-Dalloca=__builtin_alloca -mtls-dialect=gnu -I/usr/X11R7/include"
[ -f build/build.ninja ] || meson setup build -Dc_args="$NB" -Dcpp_args="$NB" --prefix=$P --buildtype=release \
    -Dgallium-drivers=radeonsi,llvmpipe -Dvulkan-drivers= -Dplatforms=x11 \
    -Dglx=dri -Degl=enabled -Dgbm=enabled -Dgles1=disabled -Dgles2=enabled \
    -Dllvm=enabled -Dshared-llvm=enabled -Dgallium-va=enabled -Dvideo-codecs=all -Dvalgrind=disabled \
    -Dlibunwind=disabled -Dlmsensors=disabled -Dzstd=disabled \
    -Dc_link_args=-Wl,-R$P/lib -Dcpp_link_args=-Wl,-R$P/lib
nice -n 15 ninja -C build -j7
DESTDIR=$W/stage ninja -C build install; cd ..

# The names that the system's X server and programs ask for.
S=$W/stage$P; mkdir -p $S/compat $S/bin
while read name file; do ln -s ../lib/$file $S/compat/$name; done <<EOF
libEGL.so libEGL.so
libEGL.so.0 libEGL.so.1
libGL.so libGL.so
libGL.so.3 libGL.so.1
libGLESv2.so libGLESv2.so
libdrm.so.3 libdrm.so.2
libdrm_amdgpu.so.1 libdrm_amdgpu.so.1
libgbm.so libgbm.so
libgbm.so.1 libgbm.so.1
EOF
# The system's X server, but not setuid and with our DRI drivers (the path
# has to keep its length).
sudo -n cat /usr/X11R7/bin/Xorg > $W/Xorg.orig
python3.13 -I - $W/Xorg.orig $S/bin/Xorg <<'EOF'
import sys
old, new = b"/usr/X11R7/lib/modules/dri\0", b"/usr/pkg/mesa26/lib////dri\0"
d = open(sys.argv[1], "rb").read()
assert len(old) == len(new) and d.count(old) == 1
open(sys.argv[2], "wb").write(d.replace(old, new))
EOF
rm -f $W/Xorg.orig
cp $D/Xserver3d $D/startx3d $S/bin/
chmod 555 $S/bin/*
put
sudo -n mkdir -p $R/etc/X11
[ -f $R/etc/X11/xorg.conf.amdgpu3d ] ||
	sudo -n cp $D/../netbsd/xorg.conf.amdgpu3d $R/etc/X11/
