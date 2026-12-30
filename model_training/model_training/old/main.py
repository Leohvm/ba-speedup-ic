import numpy as np
import matplotlib.pyplot as plt
import argparse as ap

from bitstream import IBitstream,OBitstream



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

def load_dataset(blocks) np.array():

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
        
        
class Transform:
    def __init__(self):
        self.block_dim = None  # Block dimension (to be set in subclasses)
        self.transform_matrix = None  # Transformation matrix (to be set in subclasses)
        self.inverse_transform_matrix = None  # Inverse transformation matrix (to be set in subclasses)
    """Base class for transforms"""
    def forward(self, block):
        """Forward transform"""
        raise NotImplementedError("Forward transform not implemented.")

    def inverse(self, block):
        """Inverse transform"""
        raise NotImplementedError("Inverse transform not implemented.")

def loss_function(original_block, reconstructed_block, lambda_value=1.0):
    """Calculate the loss between the original and reconstructed blocks."""
    loss = calculate_SAD(original_block, reconstructed_block) +  lambda_value * calculate_Rate()
    return loss

def calculate_Rate():
    """Calculate the rate of the encoded bitstream."""
    # This function should return the number of bits used in the encoded bitstream.
    # You can implement this based on your encoding process.
    pass
def calculate_SAD(block1, block2):
    """Calculate the Sum of Absolute Differences (SAD) between two blocks."""
    if len(block1) != len(block2):
        raise ValueError("Blocks must have the same size for SAD calculation.")
    sad = sum(abs(b1 - b2) for b1, b2 in zip(block1, block2))
    return sad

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