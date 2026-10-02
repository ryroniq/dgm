# dgm - dynamic group manager
# See LICENSE file for copyright and license details.

include config.mk

SRC = drw.c dgm.c util.c
OBJ = ${SRC:.c=.o}

all: dgm

.c.o:
	${CC} -c ${CFLAGS} $<

${OBJ}: config.h config.mk

config.h:
	cp config.def.h $@

dgm: ${OBJ}
	${CC} -o $@ ${OBJ} ${LDFLAGS}

grouptest: grouptest.c group.h util.c util.h
	${CC} -std=c99 -pedantic -Wall -Wextra -Wno-unused-parameter -g -fsanitize=address,undefined -o $@ grouptest.c util.c

test: grouptest
	./grouptest

xtest:
	sh tests/run.sh

clean:
	rm -f dgm ${OBJ} grouptest dgm-${VERSION}.tar.gz

dist: clean
	mkdir -p dgm-${VERSION}
	cp -R LICENSE Makefile README.md config.def.h config.mk\
		dgm.1 drw.h group.h util.h ${SRC} grouptest.c tests\
		dgm-${VERSION}
	tar -cf dgm-${VERSION}.tar dgm-${VERSION}
	gzip dgm-${VERSION}.tar
	rm -rf dgm-${VERSION}

install: all
	mkdir -p ${DESTDIR}${PREFIX}/bin
	cp -f dgm ${DESTDIR}${PREFIX}/bin
	chmod 755 ${DESTDIR}${PREFIX}/bin/dgm
	mkdir -p ${DESTDIR}${MANPREFIX}/man1
	sed "s/VERSION/${VERSION}/g" < dgm.1 > ${DESTDIR}${MANPREFIX}/man1/dgm.1
	chmod 644 ${DESTDIR}${MANPREFIX}/man1/dgm.1

uninstall:
	rm -f ${DESTDIR}${PREFIX}/bin/dgm\
		${DESTDIR}${MANPREFIX}/man1/dgm.1

.PHONY: all clean dist install uninstall test xtest
