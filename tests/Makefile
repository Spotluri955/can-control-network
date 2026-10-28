test_proto: test_proto.c ../app/can_proto.c ../app/can_proto.h
	gcc -Wall -Wextra -std=c99 -o $@ test_proto.c ../app/can_proto.c
	./test_proto

clean:
	rm -f test_proto
