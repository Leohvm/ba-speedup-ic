#!/usr/bin/python3


import sys
import math
import scipy
import os
import matplotlib.pyplot as plt
import seaborn as sns
import pandas as pd
from matplotlib.backends.backend_pdf import PdfPages

assert sys.version_info >= ( 3, 6 )


def getDensePoints( x, y, dydx, stepX ):
  chs        = scipy.interpolate.CubicHermiteSpline( x, y, dydx )
  numPoints  = max( 10, round( ( x[1] - x[0] ) / stepX ) )
  actualStep = ( x[1] - x[0] ) / ( numPoints - 1 )
  dense      = { float( x[0] + i * actualStep ) : float( chs( x[0] + i * actualStep ) ) for i in range( numPoints ) }
  return dense

def calcAreaPCHIP( x, y, dydx, evalPoints ):
  if evalPoints[1] <= evalPoints[0]:
    return 0.0

  chs = scipy.interpolate.CubicHermiteSpline( x, y, dydx )
  ad  = chs.antiderivative()
  return ad( evalPoints[1] ) - ad( evalPoints[0] )

def calcAreaSciPy( logRate, logDist, d, minDist, maxDist ):
  numPts = len( logRate )
  areas  = [ 0.0 ] * ( numPts - 1 )

  for i in range( numPts - 1 ):
    areas[ i ] = calcAreaPCHIP(
      logDist[ i:i+2 ],
      logRate[ i:i+2 ],
      d[ i:i+2 ],
      ( max( minDist, logDist[ i ] ), min( maxDist, logDist[ i+1 ] ) )
    )

  return [ float( x ) for x in areas ]

def getBDPoints( rate, dist ):
  assert len( rate ) > 0 and len( dist ) == len( rate )

  rate, dist = BDRate.sortOps( rate, dist )
  numPts     = len( rate )

  if numPts < 4:
    rate = [ math.log10( x ) for x in rate ]
    return [ dist, rate ]

  bdr        = BDRate()
  logRate, logDist, _, _, d = bdr.prepareArea( rate, dist )
  distStep   = ( max( logDist ) - min( logDist ) ) / 200
  dense      = {}

  for i in range( numPts - 1 ):
    dp = getDensePoints(
      logDist[ i:i+2 ],
      logRate[ i:i+2 ],
      d[ i:i+2 ],
      distStep
    )
    dense.update( dp )

  denseSorted = [ ( x, dense[ x ] ) for x in sorted( dense.keys() ) ]
  return [ x for x in zip( *denseSorted ) ]


class BDRate:
  def __init__( self ):
    self._refDist = []
    self._refRate = []
    self._tgtDist = []
    self._tgtRate = []

  def getMinMaxDist( self ):
    return max( min( self._refDist ), min( self._tgtDist ) ), \
           min( max( self._refDist ), max( self._tgtDist ) )

  @staticmethod
  def sortOps( rate, dist ):
    paired = sorted( zip( dist, rate ), reverse = True )
    dist, rate = zip( *paired )
    return list( rate ), list( dist )

  def getBDRate( self ):
    assert len( self._refRate ) > 0 and len( self._tgtRate ) > 0
    assert len( self._refDist ) == len( self._refRate )
    assert len( self._tgtDist ) == len( self._tgtRate )

    self._refRate, self._refDist = BDRate.sortOps( self._refRate, self._refDist )
    self._tgtRate, self._tgtDist = BDRate.sortOps( self._tgtRate, self._tgtDist )

    minDist, maxDist = self.getMinMaxDist()

    vA = self.calcArea( self._refRate, self._refDist, minDist, maxDist )
    vB = self.calcArea( self._tgtRate, self._tgtDist, minDist, maxDist )
    avg = ( vB - vA ) / ( maxDist - minDist )

    return ( 10.0 ** avg - 1.0 ) * 100.0

  @staticmethod
  def prepareArea( rates, dists ):
    numPts   = len( rates )
    logRate  = [ math.log10( rates[ numPts - 1 - i ] ) for i in range( numPts ) ]
    logDist  = [ dists[ numPts - 1 - i ] for i in range( numPts ) ]

    H     = [ logDist[ i + 1 ] - logDist[ i ] for i in range( numPts - 1 ) ]
    delta = [ ( logRate[ i + 1 ] - logRate[ i ] ) / H[ i ] for i in range( numPts - 1 ) ]

    d = [ 0.0 ] * numPts
    d[ 0 ] = BDRate.pchipend( H[ 0 ], H[ 1 ], delta[ 0 ], delta[ 1 ] )

    for i in range( 1, numPts - 1 ):
      d[ i ] = ( 3 * H[ i - 1 ] + 3 * H[ i ] ) / (
        ( ( 2 * H[ i ] + H[ i - 1 ] ) / delta[ i - 1 ] ) +
        ( ( H[ i ] + 2 * H[ i - 1 ] ) / delta[ i ] )
      )

    d[ numPts - 1 ] = BDRate.pchipend( H[ -1 ], H[ -2 ], delta[ -1 ], delta[ -2 ] )

    return logRate, logDist, H, delta, d

  def calcArea( self, rates, dists, minDist, maxDist ):
    numPts                   = len( rates )
    logRate, logDist, H, delta, d = self.prepareArea( rates, dists )
    areas                    = calcAreaSciPy( logRate, logDist, d, minDist, maxDist )

    b = [ 0.0 ] * ( numPts - 1 )
    c = [ 0.0 ] * ( numPts - 1 )

    for i in range( numPts - 1 ):
      c[ i ] = ( 3 * delta[ i ] - 2 * d[ i ] - d[ i + 1 ] ) / H[ i ]
      b[ i ] = ( d[ i ] - 2 * delta[ i ] + d[ i + 1 ] ) / ( H[ i ] ** 2 )

    result = 0.0

    for i in range( numPts - 1 ):
      s0 = max( logDist[ i ],     minDist )
      s1 = min( logDist[ i + 1 ], maxDist )
      s0 = min( s0, s1 )  # ensure s0 ≤ s1
      t0 = s0 - logDist[ i ]
      t1 = s1 - logDist[ i ]

      if t1 > t0:
        res  = ( t1 - t0 ) * logRate[ i ]
        res += ( t1**2 - t0**2 ) * d[ i ] / 2
        res += ( t1**3 - t0**3 ) * c[ i ] / 3
        res += ( t1**4 - t0**4 ) * b[ i ] / 4
        result += res
        assert abs( res - areas[ i ] ) < 0.01, "Error: Mismatch in area calculation."

    return result

  @staticmethod
  def pchipend( h1, h2, del1, del2 ):
    d = ( ( 2 * h1 + h2 ) * del1 - h1 * del2 ) / ( h1 + h2 )

    if d * del1 < 0:
      return 0.0
    if del1 * del2 < 0 and abs( d ) > abs( 3 * del1 ):
      return 3 * del1

    return d



def readFile(filepath):
    r = []
    d = []
    t = []
    with open(filepath, "r") as file:
        for line in file:
            entries = line.split()
            r.append(float(entries[1]))
            d.append(float(entries[3]))
            t.append(float(entries[7]))
    return r,d,t

def calcBDRate( refData,     testData ):
    bd            = BDRate()
    bd._refRate   = refData[0]
    bd._refDist   = refData[1]
    bd._tgtRate   = testData[0]
    bd._tgtDist   = testData[1]
    avgTimeDiff   = sum(abs(x - y) for x, y in zip(refData[2], testData[2]))
    avgTimeRatio  = sum(refData[2]) / sum(testData[2]) if sum(testData[2]) != 0 else 0
    geoMeanTime   = math.exp(sum(math.log(x) for x in testData[2]) / len(testData[2])) if all(x > 0 for x in testData[2]) else 0
    bdrate        = bd.getBDRate()
    return bdrate,avgTimeDiff, avgTimeRatio, geoMeanTime





def get_file_list(directory):
    """Return sorted list of regular files in a directory."""
    return sorted(
        f for f in os.listdir(directory)
        if os.path.isfile(os.path.join(directory, f))
    )


def validate_directories(dir_data):
    """Ensure all test directories contain the same files as ref_dir."""
    files = get_file_list(dir_data)
    dir_name = os.path.basename(os.path.normpath(dir_data))
    
    num_files_per_img = len(files) // 25 
    print(f"Expected number of files per image: {num_files_per_img}")
    # Checks if files with same 10 characters have 67%mode files, if not, it will raise an error.
    i= 0
    imges = []
    img = []
    for file in files:
        if i % num_files_per_img == 0:
            file_prefix = file[:15]
            if i != 0:
                print(f"Files for {file_prefix}: {img}")
                img.sort()
                imges.append(img)
                img = []

        if not file.startswith(file_prefix):
            raise RuntimeError(
                f"{dir_data}: {file} does not match expected prefix {file_prefix}"
            )
        img.append(file)
        i += 1
    if i % num_files_per_img != 0:
        raise RuntimeError(
            f"{dir_data}: {i} files, expected a multiple of {num_files_per_img}"
        )
            
    return imges,files


def compare_file(ref_file, test_file,path):
    """Compare one file and return metrics."""
    ref_data = readFile(os.path.join(path, ref_file))
    test_data = readFile(os.path.join(path, test_file))

    return calcBDRate(ref_data, test_data)


def saves_results(bdrates, time_ratios, pd1,pd2, dir_data, filename):
  """Saves BDRate vs Time Ratio, encoding time, and geometric mean encoding time for each test directory."""
  os.makedirs(f"{dir_data}../_plots/", exist_ok=True)
  plot_BDRate_vs_TimeRatio(bdrates, [x[0] for x in time_ratios], pd1,pd2)
  plot_BDRate_vs_encTime(bdrates, [x[1] for x in time_ratios], pd1,pd2)
  plot_BDRate_vs_geoMeanEncTime(bdrates, [x[2] for x in time_ratios], pd1,pd2)

def plot_BDRate_vs_TimeRatio(bdrates, time_ratios, pdf1,pdf2):
  """Saves BDRate vs Time Ratio for each test directory."""
  plt.figure(figsize=(10, 6))
  sns.lineplot(x=time_ratios, y=bdrates, color='blue')
  plt.xlabel("Average Time Ratio (Ref/Test)")
  plt.ylabel("BDRate (%)")
  plt.title("BDRate vs Time Ratio")
  pdf2.savefig()
  plt.close()

def plot_BDRate_vs_encTime(bdrates, enc_times, pdf1,pdf2):
  """Saves BDRate vs Encoding Time for each test directory."""
  plt.figure(figsize=(10, 6))
  sns.lineplot(x=enc_times, y=bdrates, color='blue')
  plt.xlabel("Average Encoding Time Differences (s)")
  plt.ylabel("BDRate (%)")
  plt.title("BDRate vs Encoding Time")
  pdf2.savefig()
  plt.close()
  
def plot_BDRate_vs_geoMeanEncTime(bdrates, geo_mean_enc_times, pdf1,pdf2):
  """Saves BDRate vs Geometric Mean Encoding Time for each test directory."""
  plt.figure(figsize=(10, 6))
  sns.lineplot(x=geo_mean_enc_times, y=bdrates, color='blue')
  plt.xlabel("Geometric Mean Encoding Time (s)")
  plt.ylabel("BDRate (%)")
  plt.title("BDRate vs Geometric Mean Encoding Time")
  pdf1.savefig()
  pdf2.savefig()
  plt.close()
  
  
def process_files(imgs, dir_data):
    """Run comparisons for all files."""
    with PdfPages(f"{dir_data}../_plots/Allplots.pdf") as pdf1:
        for index,img in enumerate(imgs):
          img_str = img[0].split('_')[0] # Use string till first underscore as the image identifier
          print(f"\n=== {img_str} ===")
          with PdfPages(f"{dir_data}../_plots/plots{img_str}.pdf") as pdf2:
              list_bdrate = []
              list_time_ratio = []
              list_modes = []
              refrence_file = img[-4]
              rest_files = img[:-4] + img[-4:]  # All files except the reference file
              print(f"Reference file: {refrence_file}")
              for test_file in rest_files:
                  bdrate, avgTimeDiff, avgTimeRatio, geoMeanTime = compare_file(
                      refrence_file,
                      test_file,
                      dir_data
                  )
                  print(f"{bdrate:8.3f}% @ {avgTimeRatio:8.3f}x , Mode: {os.path.basename(test_file).split('/')[-1]}")
                  list_bdrate.append(bdrate)
                  list_time_ratio.append((avgTimeRatio, avgTimeDiff, geoMeanTime))
                  list_modes.append(os.path.basename(test_file).split('/')[-1]) # last part of the path name as mode
              # Plotting
              saves_results(list_bdrate, list_time_ratio, pdf1,pdf2, dir_data, img[0][:15])
        
            

def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} DIR_DATA")
        sys.exit(1)
    dir_data = sys.argv[1]
    
    print(f"Processing directory: {dir_data}")
    imgs,filenames = validate_directories(dir_data)
    print(f"Found {len(imgs)} sets of files to compare.")
    process_files(imgs, dir_data)
    print("Processing complete. Plots saved in the '_plots' directory.")


if __name__ == "__main__":
    main()

