CC=gcc
AR=ar
CFLAGS=-march=native -flto=auto -O3 -std=gnu11
CEXTRA=-Wall   -Werror -Wno-error=stringop-overflow


main:
	${CC}  main.c  -I./box3d/include ./box3d/build/src/libbox3d.a  -lm -lpthread -o m ${CFLAGS} ${CEXTRA} -Linclude -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -I./tinyemu-2019-12-21

test:
	${CC}  test.c  -I./box3d/include ./box3d/build/src/libbox3d.a  -lm -lpthread -o m ${CFLAGS} ${CEXTRA} -Linclude -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -I./tinyemu-2019-12-21 -lvterm




fetchdep:
	curl -LO 'https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz'
	curl -LO 'https://www.bellard.org/tinyemu/tinyemu-2019-12-21.tar.gz'
	curl -LO 'https://github.com/erincatto/box3d/archive/refs/tags/v0.1.0.tar.gz'
	echo 'Dependency Tarballs fetched. Unpack them manually.'

dep:
	AR=$(AR) CFLAGS="$(CFLAGS)" CC="$(CC)" bash build_raylib.sh
	bash -c " cd box3d && ./build.sh"
clean:
	make -C raylib/src clean
	rm -rf box3d/build box3d/.fetchcontent-cache
	rm a.out m ./include/*.a
