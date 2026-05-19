

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>

static constexpr uint64_t firstValue = 0xAAAAAAAAAAAAAAAAull;
static constexpr uint64_t secondValue = 0x5555555555555555ull;

std::atomic<bool> stopRequested {false};

void writerThread(volatile uint64_t* valuePointer)
{
	while (!stopRequested.load(std::memory_order_relaxed))
	{
		*valuePointer = firstValue;
		*valuePointer = secondValue;
	}
}

void readerThread(volatile uint64_t* valuePointer)
{
	uint64_t readCount = 0;

	while (!stopRequested.load(std::memory_order_relaxed))
	{
		uint64_t value = *valuePointer;

		if (value != firstValue && value != secondValue)
		{
			stopRequested.store(true, std::memory_order_relaxed);

			std::cout << "torn value observed\n";
			std::cout << std::hex;
			std::cout << "value: 0x" << value << '\n';
			std::cout << std::dec;
			std::cout << "after reads: " << readCount << '\n';

			return;
		}

		++readCount;
	}
}

int main(int argumentCount, char** argumentValues)
{
	bool useAlignedAddress = argumentCount >= 2 && std::string(argumentValues[1]) == "aligned";

	void* rawMemory = nullptr;

	const std::size_t cacheLineSize = 128;

	if (posix_memalign(&rawMemory, cacheLineSize, cacheLineSize * 2) != 0)
	{
		return 1;
	}

	std::memset(rawMemory, 0, cacheLineSize * 2);

	std::byte* baseAddress = static_cast<std::byte*>(rawMemory);

	std::byte* testAddress = nullptr;

	if (useAlignedAddress)
	{
		testAddress = baseAddress + cacheLineSize;
	}
	else
	{
		testAddress = baseAddress + cacheLineSize - 4;
	}

	volatile uint64_t* valuePointer = reinterpret_cast<volatile uint64_t*>(testAddress);

	std::cout << "base address: " << rawMemory << '\n';
	std::cout << "test address: " << static_cast<void*>(testAddress) << '\n';
	std::cout << "mode: " << (useAlignedAddress ? "aligned" : "split cache line") << '\n';

	std::thread writer(writerThread, valuePointer);
	std::thread reader(readerThread, valuePointer);

	reader.join();

	stopRequested.store(true, std::memory_order_relaxed);
	writer.join();

	free(rawMemory);

	return 0;
}
