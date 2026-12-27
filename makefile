CC=gcc
AR=ar
CFLAGS=-march=native -flto=auto -O3 -std=gnu11
CEXTRA=-Wall   -Werror -Wno-error=stringop-overflow


main:
	${CC}  main.c  -I./box3d/include ./box3d/build/src/libbox3d.a  -lm -lpthread -o codeconquest.o ${CFLAGS} ${CEXTRA} -Linclude -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -I./tinyemu-2019-12-21  -lvterm -c 
	cd tinyemu-2019-12-21  && ${CC} -DCURL_DISABLE_TYPECHECK -O2 -Wall -g -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE -MMD -flto=auto -march=native -D_GNU_SOURCE -DCONFIG_VERSION=\"2019-12-21\" -DCONFIG_RISCV_MAX_XLEN=64 -c -o temu.o temu.c -Dmain=temu_main && cd ..
	${CC} codeconquest.o  tinyemu-2019-12-21/*.o  -o m -flto=auto -march=native -O3  -I./box3d/include ./box3d/build/src/libbox3d.a  -lm -lpthread  ${CFLAGS} ${CEXTRA} -Linclude -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -I./tinyemu-2019-12-21  -lvterm 

test:
	#${CC}  test.c  -I./box3d/include ./box3d/build/src/libbox3d.a  -lm -lpthread -o m ${CFLAGS} ${CEXTRA} -Linclude -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -I./tinyemu-2019-12-21 -lvterm
	#make -C tinyemu-2019-12-21
	cd tinyemu-2019-12-21  && ${CC} -DCURL_DISABLE_TYPECHECK -O2 -Wall -g -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE -MMD -flto=auto -march=native -D_GNU_SOURCE -DCONFIG_VERSION=\"2019-12-21\" -DCONFIG_RISCV_MAX_XLEN=64 -c -o temu.o temu.c -Dmain=temu_main && cd ..
	${CC} -DCURL_DISABLE_TYPECHECK -O2 -Wall -g -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE -MMD -flto=auto -march=native -D_GNU_SOURCE -DCONFIG_VERSION=\"2019-12-21\" -DCONFIG_RISCV_MAX_XLEN=64 -c  -o test.o test.c  -flto=auto -march=native
	${CC} test.o  tinyemu-2019-12-21/*.o  -o linked -Linclude -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -I./tinyemu-2019-12-21 -lvterm  -lm -lpthread   -flto=auto -march=native -O3


fetchdep:
	curl -LO 'https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz'
	curl -LO 'https://www.bellard.org/tinyemu/tinyemu-2019-12-21.tar.gz'
	curl -LO 'https://github.com/erincatto/box3d/archive/refs/tags/v0.1.0.tar.gz'
	echo 'Dependency Tarballs fetched. Run `make extractdep` now, followed by `make patchdep`'

extractdep:
	tar xvf 6.2.tar.gz
	tar xvf v0.1.0.tar.gz
	tar xvf tinyemu-2019-12-21.tar.gz
	mv raylib-6.2 raylib
	rm 6.2.tar.gz
	mv box3d-0.1.0 box3d
	rm v0.1.0.tar.gz
	rm tinyemu-2019-12-21.tar.gz
	echo 'Dependencies Extracted. Run `make patchdep`'

patchdep:
	cat patches/tinyemu-2019-12-21_makefile.patch | patch tinyemu-2019-12-21/Makefile
	cat patches/tinyemu-2019-12-21_riscv_machine.c.patch | patch tinyemu-2019-12-21/riscv_machine.c
	cat patches/tinyemu-2019-12-21_temu.c.patch | patch tinyemu-2019-12-21/temu.c
	cat patches/raylib_config.h.patch | patch raylib/src/config.h
	echo 'Dependencies fetched and patched successfully. Build with `make dep`'

dep:
	AR=$(AR) CFLAGS="$(CFLAGS)" CC="$(CC)" bash build_raylib.sh
	cd box3d && chmod +x ./build.sh ; ./build.sh
	make -C tinyemu-2019-12-21
	echo '`make` should work now.'

clean:
	rm -rf box3d/build box3d/.fetchcontent-cache
	rm a.out m ./include/*.a codeconquest.o
	make -C raylib/src clean


scrub: 
	rm -rf raylib box3d tinyemu-2019-12-21
