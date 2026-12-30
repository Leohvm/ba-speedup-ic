

class OBitstream:
    """output bitstream"""

    def __init__(self, filename):
        self.file = open(filename, 'wb')
        self.next_byte: int = 0
        self.bit_count: int = 0

    def add_bit(self, bit):
        """append single bit to bitstream"""
        self.next_byte = (self.next_byte << 1) | int(bool(bit))
        self.bit_count += 1
        if self.bit_count == 8:
            self.file.write(self.next_byte.to_bytes(1, 'big'))
            self.next_byte = 0
            self.bit_count = 0

    def add_bits(self, bit_pattern: int, num_bits: int):
        """
        Append multiple bits to the bistream:
            - numBits >= 0 specifies the number of bits
            - bitPattern is an unsigned integer :
              the numBits least significant bits are
              added to the bitstream , where the most
              significant bit of these is added first
        """
        while num_bits:
            num_bits -= 1
            self.add_bit((bit_pattern >> num_bits) & 1)

    def finish(self):
        """fill last byte"""
        if self.bit_count:
            self.add_bits(0, 8-self.bit_count)
        self.file.close()



class IBitstream:
    """input bitstream"""

    def __init__(self, filename):
        self.file = open(filename, 'rb')
        self.current_byte: int = 0
        self.available_bits: int = 0
        self.eof_reached = False

    def get_bit(self):
        """read single bit"""
        if self.available_bits == 0:
            self.current_byte = 0
            self.available_bits = 8
            if not self.eof_reached:
                next_byte = self.file.read(1)
                if not len(next_byte):
                    self.eof_reached = True
                else:
                    self.current_byte = next_byte[0]
        self.available_bits -= 1
        return (self.current_byte >> self.available_bits) & 1

    def get_bits(self, num_bits: int):
        """
        Read multiple bits from the bistream:
            - numBits >= 0 specifies the number of bits
            - return unsigned integer :
              the numBits least significant bits are
              read from the bitstream , where the most
              significant bit of these is read first
        """
        value = 0
        while num_bits:
            value = (value << 1) | self.get_bit()
            num_bits -= 1
        return value

