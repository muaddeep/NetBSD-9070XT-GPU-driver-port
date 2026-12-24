#!/bin/sh
# libdrm + Mesa 26 into /usr/pkg/mesa26 only; built as the user.
set -ex
W=$HOME/lenovo/mesa; D=$HOME/lenovo/amdgpu-port/userland; P=/usr/pkg/mesa26
export PATH=$W/bin:$PATH:/usr/pkg/bin:/usr/pkg/sbin:/sbin:/usr/sbin
cd $W; rm -f done; trap 'echo "exit $?" > $W/done' EXIT
mkdir -p bin; ln -sf /usr/pkg/bin/python3.13 bin/python3
if [ ! -d mesa-26.3.2 ]; then
	(xz -dc mesa.tar.xz | tar xf -) & (xz -dc libdrm.tar.xz | tar xf -); wait
	(cd libdrm-2.4.134 && python3.13 -I $D/libdrm-bsd.py)
	cd mesa-26.3.2
	sed -i '1i\
#ifndef STN_UNDEF\
#define STN_UNDEF 0\
#endif' src/amd/common/ac_rtld.c
	python3.13 -I $D/mesa-netbsd.py
	cd ..
fi
[ -d $P ] || { sudo -n mkdir $P; sudo -n chown $(id -un) $P; }
if [ ! -f $P/lib/pkgconfig/libdrm_amdgpu.pc ]; then
	cd libdrm-2.4.134
	meson setup build --prefix=$P -Damdgpu=enabled -Dradeon=disabled -Dintel=disabled \
	    -Dnouveau=disabled -Dvmwgfx=disabled -Dtests=false -Dman-pages=disabled \
	    -Dvalgrind=disabled -Dc_link_args=-Wl,-R$P/lib
	ninja -C build install; cd ..
fi
export PKG_CONFIG_PATH=$P/lib/pkgconfig:/usr/X11R7/lib/pkgconfig:/usr/pkg/lib/pkgconfig
cd mesa-26.3.2
NB="-Dalloca=__builtin_alloca -mtls-dialect=gnu -I/usr/X11R7/include"
[ -f build/build.ninja ] || meson setup build -Dc_args="$NB" -Dcpp_args="$NB" --prefix=$P --buildtype=release \
    -Dgallium-drivers=radeonsi,llvmpipe -Dvulkan-drivers= -Dplatforms=x11 \
    -Dglx=dri -Degl=enabled -Dgbm=enabled -Dgles1=disabled -Dgles2=enabled \
    -Dllvm=enabled -Dshared-llvm=enabled -Dvideo-codecs= -Dvalgrind=disabled \
    -Dlibunwind=disabled -Dlmsensors=disabled -Dzstd=disabled \
    -Dc_link_args=-Wl,-R$P/lib -Dcpp_link_args=-Wl,-R$P/lib
nice -n 15 ninja -C build -j7
ninja -C build install
