# PC에서 링 버퍼, 키 해석기, 줄 편집기를 시험합니다:  make
SRC  = ../../DOS769/Core/Src
INC  = ../../DOS769/Core/Inc
CFLAGS = -std=gnu11 -Wall -Wextra -g -Istubs -I$(INC)

test: test_input
	./test_input

test_input: test_input.c $(SRC)/ringbuf.c $(SRC)/keyboard.c $(SRC)/readline.c
	$(CC) $(CFLAGS) $^ -o $@

clean:
	rm -f test_input
