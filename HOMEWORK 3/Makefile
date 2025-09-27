CC = gcc
CFLAGS = -Wall -Wextra -std=c99
TARGET = mini_fs
OBJS = main.o fs.o
TEST_INPUT = tests/commands.txt
TEST_EXPECTED = tests/expected_output.txt
TEST_OUTPUT = tests/output.txt

.PHONY: all clean check reset

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $<

check: $(TARGET)
	./$(TARGET) < $(TEST_INPUT) > $(TEST_OUTPUT) 2>/dev/null
	@# BOM temizliği (gizli farklar varsa)
	sed -i '1s/^\xEF\xBB\xBF//' $(TEST_OUTPUT)
	sed -i '1s/^\xEF\xBB\xBF//' $(TEST_EXPECTED)
	@# Karşılaştır
	@diff -u $(TEST_EXPECTED) $(TEST_OUTPUT) || { echo "\n❌ Output mismatch!"; exit 1; }
	@echo "✅ Test passed: Output matches expected."

clean:
	rm -f $(OBJS) $(TARGET) disk.img
	rm -f $(TEST_OUTPUT)

reset: clean
	rm -f $(TEST_EXPECTED)
	touch $(TEST_EXPECTED)


