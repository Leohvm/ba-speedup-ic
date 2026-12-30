#!/usr/bin/python3


import sys
import math
import scipy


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




if __name__ == "__main__":
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} (refDataFile) (testDataFile)")
        exit(0)
    refName       = sys.argv[1]
    testName      = sys.argv[2]
    refData       = readFile(refName)
    testData      = readFile(testName)
    bd            = BDRate()
    bd._refRate   = refData[0]
    bd._refDist   = refData[1]
    bd._tgtRate   = testData[0]
    bd._tgtDist   = testData[1]
    avgTimeRatio  = sum(refData[2])/sum(testData[2])
    bdrate        = bd.getBDRate()
    print( f"{bdrate:.3f} % @ {avgTimeRatio:.3f} x" )
