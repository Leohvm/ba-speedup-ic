import numpy as np
import matplotlib.pyplot as plt
import argparse as ap

from arithCoding import Arith_enc,Arith_dec
from bitstream import IBitstream,OBitstream
from pmf import PmfAdaptive
# Reads in PGM Image and returns NxN Block size
def read_input(file_name,block_dim):
    # ----- read all samples into list -----
    with open(file_name, 'rb') as file:
        # detect PGM (P5) header and parse ASCII header
        _ = file.read(2)
        tokens = []
        token = b''
        while len(tokens) < 3:
            ch = file.read(1)
            if ch.isspace():
                if token:
                    tokens.append(token.decode('ascii'))
                    token = b''
            else:
                token += ch

        width = int(tokens[0])
        height = int(tokens[1])
        maxval = int(tokens[2])
        samples = file.read()
        blocks_x = width // block_dim
        blocks_y = height // block_dim
        blocks = []
        for by in range(blocks_y):
            for bx in range(blocks_x):
                start_y = by * block_dim
                start_x = bx * block_dim
                block_bytes = bytearray()
                for row in range(block_dim):
                    y = start_y + row
                    row_start = y * width + start_x
                    row_end = row_start + block_dim
                    # slice from samples (ensure within total_pixels)
                    block_bytes.extend(samples[row_start:row_end])
                blocks.append(bytes(block_bytes))
        return width,height,maxval,blocks

def write_output(file_name, width, height, maxval, blocks,block_dim):
    # casts blocks into np-array
    blocks = np.asarray(blocks)
    # calculates blocks per row/col
    blocks_per_row = width // block_dim
    blocks_per_col = height // block_dim
    # reshape blocks into grid
    blocks = blocks.reshape(
        blocks_per_col,
        blocks_per_row,
        block_dim,
        block_dim
    )
    # interleave block rows/cols into image
    image = blocks.transpose(0, 2, 1, 3).reshape(height, width)
    image = image.astype(np.uint8)

    with open(file_name, 'wb') as file:
        # Write PGM header
        file.write(b"P5\n")
        file.write(f"{width} {height}\n".encode())
        file.write(f"{maxval}\n".encode())

        # Write image data
        file.write(image.tobytes())

def calculate_PSNR_curve(original_blocks,decoded_blocks):
    mse_list = []
    psnr_list = []
    for orig_block, dec_block in zip(original_blocks, decoded_blocks):
        orig_array = np.frombuffer(orig_block, dtype=np.uint8).astype(np.float32)
        dec_array = np.frombuffer(dec_block.tobytes(), dtype=np.uint8).astype(np.float32)
        mse = np.mean((orig_array - dec_array) ** 2)
        mse_list.append(mse)
        if mse == 0:
            psnr = float('inf')  # Infinite PSNR for identical blocks
        else:
            psnr = 10 * np.log10((255 ** 2) / mse)
        psnr_list.append(psnr)
    return mse_list, psnr_list

def plot_PSNR_curve(original_blocks,decoded_blocks):
    mse_list, psnr_list = calculate_PSNR_curve(original_blocks, decoded_blocks)
    plt.plot(psnr_list)
    plt.xlabel('Block Index')
    plt.ylabel('PSNR (dB)')
    plt.title('PSNR Curve')
    plt.grid(True)
    plt.show()

class Quantizer:
    def __init__(self,n_parm,stepsize):
        self.blocksize : int = n_parm * n_parm
        self.stepsize : int = stepsize # stepsize = ∆

    def encode(self,blocks):
        """
        Input: a list of blocks with size n_parm x n_parm
        Output: list of quantization indices (flattened blocks) and min/max quantization index
        """
        quantization_index_list : list[int] = []
        max_quant_index = 0
        min_quant_index = 0
        for block in blocks:
            for byte in block:
                # subtraction of 128, division by the quantization step size ∆, and rounding to the nearest integer.
                quantization_index = int(round((byte-128) / self.stepsize))
                # update min/max quant_index
                if max_quant_index < quantization_index:
                    max_quant_index = quantization_index
                if min_quant_index > quantization_index:
                    min_quant_index = quantization_index
                quantization_index_list.append(quantization_index)
        return quantization_index_list,max_quant_index,min_quant_index


    def decode(self,encoded_blocks,num_blocks):
        """
        Input: a list of quantization indices (flattened blocks)
        Output: list of dequantized blocks and flattened version
        """
        blocks_flatten : list[int] = []
        for quantization_index in encoded_blocks:
            # multiplication with the quantization step size ∆, and addition of 128.
            s = int(round((self.stepsize * quantization_index) + 128))
            blocks_flatten.append(s)
        # rebuild 8x8 block
        blocks = [blocks_flatten[i*self.blocksize:(i+1)*self.blocksize] for i in range(num_blocks)]
        return blocks,blocks_flatten

class DCTQuantizer:
    def __init__(self,n_parm,stepsize):
        self.blocksize : int = n_parm * n_parm
        self.stepsize : int = stepsize # stepsize = ∆
        self.n_parm : int = n_parm

    def get_dct_transform(self):
        print("Computing DCT-II Matrix...")
        # Compute DCT-II Matrix of size n_parm (separable DCT-II)
        A_DCT = np.zeros((self.n_parm,self.n_parm))
        for k in range(self.n_parm):
            for n in range(self.n_parm):
                if k == 0:
                    A_DCT[k][n] = 1 / np.sqrt(self.n_parm)
                else:
                    A_DCT[k][n] = np.sqrt(2 / self.n_parm) * np.cos((np.pi * (2*n + 1) * k) / (2 * self.n_parm))
        print("DCT-II Matrix Computed.")
        return A_DCT


    def encode(self,blocks):
        dct_matrix = self.get_dct_transform()
        quantization_index_list : list[int] = []
        max_quant_index = 0
        min_quant_index = 0
        for byte_block in blocks:
            # reshape byte block into 2D array
            block = np.frombuffer(byte_block, dtype=np.uint8).reshape((self.n_parm, self.n_parm))
            # Horizontal DCT of input block u^* = s * A^T_DCT
            u_star = block @ dct_matrix.T
            # Vertical DCT of intermediate block u = A_DCT * u^*
            u = dct_matrix @ u_star
            # Quantization of DCT coefficients
            u = np.round(u / self.stepsize).astype(int)
            # update min/max quant_index
            if np.max(u) > max_quant_index:
                max_quant_index = np.max(u)
            if np.min(u) < min_quant_index:
                min_quant_index = np.min(u)
            # flatten and add to list
            quantization_index_list.extend(u.flatten())
        return quantization_index_list,max_quant_index,min_quant_index

    def decode(self,encoded_blocks : list[int],num_blocks : int):
        dct_matrix = self.get_dct_transform()
        # rebuild 8x8 block
        blocks = np.array([encoded_blocks[i * self.blocksize:(i + 1) * self.blocksize] for i in range(num_blocks)])
        dequantized_blocks : list[np.ndarray] = []
        dequantized_blocks_flatten = []
        for block_1d in blocks:
            block = block_1d.reshape((self.n_parm,self.n_parm))
            # dequantization of DCT coefficients
            block = block * self.stepsize
            # s* = u' * A_DCT
            s_star = block @ dct_matrix
            # s = A^T_DCT * s*
            s = dct_matrix.T @ s_star
            # Clip values to [0,255] and convert to int
            s = np.clip(np.round(s), 0, 255).astype(int)
            dequantized_blocks.append(s)
        return dequantized_blocks, dequantized_blocks_flatten


class QuantImageCodec:
    def __init__(self,n_parm,stepsize,num_blocks,u,v,is_uniform : bool = True):
        self.n_parm : int = n_parm
        self.blocksize : int = n_parm * n_parm
        self.stepsize : int = stepsize
        self.U : int = u
        self.V : int = v
        self.num_blocks : int = num_blocks
        if is_uniform:
            self.Quantizer = Quantizer(n_parm=self.n_parm,stepsize = self.stepsize)
        else:
            self.Quantizer = DCTQuantizer(n_parm=self.n_parm,stepsize = self.stepsize)


    def encode(self,blocks):
        print("Encoding...")

        # Initialize Bitstream + add Header
        bit_stream = OBitstream("tmp/bitstream")
        bit_stream.add_bits(self.n_parm, 8)
        bit_stream.add_bits(self.stepsize, 8)
        bit_stream.add_bits(self.U, 8)
        bit_stream.add_bits(self.V, 8)

        # Quantization
        quantized_index_list,max_qi,min_qi = self.Quantizer.encode(blocks)

        pmf_size = max_qi - min_qi + 1
        if pmf_size < 2:
            pmf_size = 2 # minimum pmf size is 2

        bit_stream.add_bits(pmf_size, 16)
        bit_stream.add_bits(len(quantized_index_list), 32)
        # min_qi is offset of the quantization indices
        bit_stream.add_bits(min_qi,16)

        # Initialize adaptive pmf
        pmf = PmfAdaptive(self.V,pmf_size)

        # arithmetic encoder
        aenc = Arith_enc(self.U, self.V,bit_stream)
        for index in quantized_index_list:
            aenc.encode(int(index-min_qi),pmf)
        aenc.terminate()

        # Finish bitstream
        bit_stream.finish()

    def decode(self):
        print("Decoding...")

        # Initialize Bitstream + read Header
        bit_stream = IBitstream("tmp/bitstream")
        self.n_parm = bit_stream.get_bits(8)
        self.stepsize = bit_stream.get_bits(8)
        self.U = bit_stream.get_bits(8)
        self.V = bit_stream.get_bits(8)
        print(f"reading in values: {self.n_parm, self.stepsize, self.U, self.V}")

        # Initialize adaptive PMF
        pmfsize = bit_stream.get_bits(16)
        pmf = PmfAdaptive(self.V,pmfsize)

        # Reading in how many q_indexes to decode and Offset
        num_quant_index = bit_stream.get_bits(32)
        offset = bit_stream.get_bits(16)
        offset = offset if offset < (1 << 15) else offset - (1 << 16)
        # Read Bitstream and use arithmetic decoder
        arith_dec = Arith_dec(self.U,self.V,bit_stream)
        blocks = []
        for i in range(num_quant_index):
            symbol = arith_dec.decode(pmf)
            blocks.append(symbol+offset)

        # Dequantization
        d_blocks,d_blocks_flatten = self.Quantizer.decode(blocks,self.num_blocks)
        return d_blocks,d_blocks_flatten


def main():
    # Command line arguments
    arg_parser = ap.ArgumentParser(description="Quantization Image Codec")
    arg_parser.add_argument('--input', type=str, help='Input PGM file', default='input/kodim01.pgm')
    arg_parser.add_argument('--output', type=str, help='Output PGM file', default='output/kodim01.pgm')
    arg_parser.add_argument('--n_parm', type=int, help='Block_dim/n_parm [1-256]', default=16)
    arg_parser.add_argument("--stepsize", type=int, help='Quantization stepsize [1-256]', default=1)
    arg_parser.add_argument("--u", type=int, help='Arithmetic coding parameter U [1-256]', default=15)
    arg_parser.add_argument("--v", type=int, help='Arithmetic coding parameter V [1-256]', default=15)
    arg_parser.add_argument('--quantizer', type = str, help='Quantizer type: "uniform" or "dct"', default='uniform')
    args = arg_parser.parse_args()
    # PARMS
    file_input = args.input
    file_output = args.output
    n_parm : int = args.n_parm
    stepsize : int = args.stepsize
    u : int = args.u
    v : int = args.v
    # Read PGM file and define num_blocks
    w,h,mv,blocks = read_input(file_input,n_parm)
    num_blocks = len(blocks)
    # Initialize CODEC
    if args.quantizer == 'uniform':
        codec = QuantImageCodec(n_parm,stepsize,num_blocks,u,v,True)
    elif args.quantizer == 'dct':
        codec = QuantImageCodec(n_parm,stepsize,num_blocks,u,v,False)
    else:
        raise ValueError("Invalid quantizer type. Choose 'uniform' or 'dct'.")
    # ENCODE
    codec.encode(blocks)
    # DECODE
    decoded_blocks,decoded_blocks_flatten = codec.decode()
    # Reconstruct Image and write output PGM file
    print("Writing output image...")
    write_output(file_output,width=w,height=h,maxval=mv,blocks=decoded_blocks,block_dim= n_parm)
    #print("Plotting PSNR curve...")
    #plot_PSNR_curve(blocks,decoded_blocks)
if __name__ == '__main__':
    main()
