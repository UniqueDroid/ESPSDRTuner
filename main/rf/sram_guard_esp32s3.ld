ASSERT(_iram_end <= 0x403c0000, "RF capture memory overlaps IRAM")
ASSERT(_data_end <= 0x3fcd0000, "RF capture memory overlaps data")
ASSERT(_bss_end <= 0x3fcd0000, "RF capture memory overlaps BSS")
