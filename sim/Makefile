CFLAGS = -Wall -Wextra -O2 -std=c99
SRC = can_bus.c sim_main.c ../app/node.c ../app/master.c ../app/can_proto.c

can_sim: $(SRC) can_bus.h ../app/*.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f can_sim
