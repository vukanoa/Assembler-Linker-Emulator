all:
	bison misc/parser.y
	flex misc/lexer.l
	g++ misc/lexer.cpp misc/parser.cpp src/assembler.cpp src/main.cpp -o tests/tools/assembler
	g++ src/linker.cpp -o tests/tools/linker
	g++ src/emulator.cpp -o tests/tools/emulator

test1:
	@tests/tools/assembler -o tests/test1/small.o tests/test1/small.s
	@tests/tools/assembler -o tests/test1/big.o tests/test1/big.s
	@tests/tools/linker -hex -place=tanjir_sek@0x40000000 -o tests/test1/program.hex tests/test1/small.o tests/test1/big.o
	@tests/tools/emulator tests/test1/program.hex

test2:
	@tests/tools/assembler -o tests/test2/small.o tests/test2/small.s
	@tests/tools/assembler -o tests/test2/big.o tests/test2/big.s
	@tests/tools/assembler -o tests/test2/novi_check.o tests/test2/novi_check.s
	@tests/tools/assembler -o tests/test2/osam_sve.o tests/test2/osam_sve.s
	@tests/tools/linker -hex -place=tanjir_sek@0x40000000 -o tests/test2/program.hex tests/test2/small.o tests/test2/big.o tests/test2/novi_check.o tests/test2/osam_sve.o
	@tests/tools/emulator tests/test2/program.hex

small_test:
	@tests/tools/emulator output.hex

clean:
	rm -f misc/lexer.hpp misc/lexer.cpp misc/parser.hpp misc/parser.cpp
	rm -f tests/tools/assembler
	rm -f tests/tools/linker
	rm -f tests/tools/emulator
	rm tests/test1/program.hex tests/test1/small.o tests/test1/big.o
	rm tests/test2/program.hex tests/test2/small.o tests/test2/big.o tests/test2/novi_check.o tests/test2/osam_sve.o
	# rm tests/handler.o tests/isr_software.o tests/isr_terminal.o tests/isr_timer.o tests/main.o tests/math.o
