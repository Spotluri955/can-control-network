CFLAGS = -Wall -Wextra -std=c99

all: test_proto test_crc

test_proto: test_proto.c ../app/can_proto.c ../app/can_proto.h
	gcc $(CFLAGS) -o $@ test_proto.c ../app/can_proto.c
	./test_proto

test_crc: test_crc.c ../sim/can_bus.c ../app/node.c ../app/master.c ../app/can_proto.c
	gcc $(CFLAGS) -o $@ test_crc.c ../sim/can_bus.c ../app/node.c ../app/master.c ../app/can_proto.c
	./test_crc

clean:
	rm -f test_proto test_crc

.PHONY: all clean
