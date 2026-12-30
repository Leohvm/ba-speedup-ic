
import os
import sys
import copy
import numpy                as      np
import math                 as      math
from   tqdm                 import  tqdm
from   scipy.special        import  gammaln
from   scipy.linalg         import  logm,expm

from   general.dataReading  import  DataSet,DataReader,detectBytesPerSample





#----------------------------------------------------------
#
#   Discrete Cosine Transform (DCT) matrix  [type=1..8]
#
#----------------------------------------------------------
def createDCT( N, type=2 ):
    #----- derive key parameters from type -----
    t       = ( max( 1, type ) - 1 ) & 7
    a, b, c = t & 1, ( t >> 1 ) & 1, ( t >> 2 ) & 1
    d       = [ -2, 0, 0, 0, -1, -1, -1, 1 ][ t ]
    #----- create basic matrix -----
    nscale  = 1 / ( 2 * N + d ) if 2 * N + d > 0 else 4  # special case only for trivial setting ( type=1 and N=1 )
    mscale  = np.sqrt(  4 * nscale )
    fscale  = 0.5 * np.pi * nscale
    matrix  = np.zeros( ( N, N ) )
    for k in range( 0, N ):
        freqHalf = fscale * ( 2 * k + b )
        for n in range( 0, N ):
            matrix[ k, n ] = mscale * np.cos( freqHalf * ( 2 * n + a ) )
    #--- final row/column scaling ----
    rowColScale = 1. / np.sqrt(2)
    if a == 0:
        matrix[:,   0 ] = matrix[:,   0 ] * rowColScale
    if b == 0 and a == c:
        matrix[:, N-1 ] = matrix[:, N-1 ] * rowColScale
    if b == 0:
        matrix[     0 ] = matrix[     0 ] * rowColScale
    if a == 0 and b == c:
        matrix[   N-1 ] = matrix[   N-1 ] * rowColScale
    return  matrix



#----------------------------------------------------------
#
#   Discrete Sine Transform (DST) matrix  [type=1..8]
#
#----------------------------------------------------------
def createDST( N, type=7 ):
    #----- derive key parameters from type -----
    t       = ( max( 1, type ) - 1 ) & 7
    a, b, c = 2 - ( t & 1 ), 2 - ( ( t >> 1 ) & 1 ), 2 - ( ( t >> 2 ) & 1 )
    d       = [ 2, 0, 0, 0, 1, 1, 1, -1 ][ t ]
    #----- create basic matrix -----
    nscale  = 1 / ( 2 * N + d )
    mscale  = np.sqrt(  4 * nscale )
    fscale  = 0.5 * np.pi * nscale
    matrix  = np.zeros( ( N, N ) )
    for k in range( 0, N ):
        freqHalf = fscale * ( 2 * k + b )
        for n in range( 0, N ):
            matrix[ k, n ] = mscale * np.sin( freqHalf * ( 2 * n + a ) )
    #--- final row/column scaling ----
    rowColScale = 1. / np.sqrt(2)
    if b == 1 and a == c:
        matrix[:, N-1 ] = matrix[:, N-1 ] * rowColScale
    if a == 1 and b == c:
        matrix[   N-1 ] = matrix[   N-1 ] * rowColScale
    return  matrix



#----------------------------------------------------------
#
#   Discrete Trigonometric Transform (DCT-1..8, DST-1..8, or Identity)
#
#----------------------------------------------------------
__valid_dtt_types = [ 'dct1', 'dct2', 'dct3', 'dct4', 'dct5', 'dct6', 'dct7', 'dct8', 
                      'dst1', 'dst2', 'dst3', 'dst4', 'dst5', 'dst6', 'dst7', 'dst8', 
                      'identity' ]

def getDttTypes():
    return __valid_dtt_types

def createDTT( N, type='dct2' ):
    try: 
        typeId = __valid_dtt_types.index( type )
    except:
        print( "ERROR: createDTT(): Unknown transform type \"%s\"." % type, file=sys.stderr )
        raise
    else:
        if   ( typeId >= 16 ):
            return np.eye( N )
        elif ( typeId >= 8 ):
            return createDST( N, typeId - 7 )
        return     createDCT( N, typeId + 1 )



#----------------------------------------------------------
#
#   Separable Discrete Trigonometric Transform (for stacked row vectors)
#
#----------------------------------------------------------
def getDtt2dTypes():
    types = []
    types.extend( __valid_dtt_types )
    for hor in __valid_dtt_types:
        for ver in __valid_dtt_types:
            types.append( hor + '-' + ver )
    return types

def createDTT2d( W, H, hor, ver=None ):     # if ver==None, hor could be a combined string such as 'dct2-dst7' (otherwise ver=hor is used)
    if ver is None:
        types  = hor.split( '-' )
        hor    = types[0]
        ver    = types[-1]
    horMat = createDTT( W, hor )
    verMat = createDTT( H, ver )
    cmbMat = np.kron( verMat, horMat )   # transform matrix for stacked row vectors (i.e., raster scan order) 
    return cmbMat




#----------------------------------------------------------
#
#   Calculate Correlation Matrix (with data reader)
#
#----------------------------------------------------------
def calcCorrMat_DataReader( data_reader, verbose=False ):
    sample_size     = data_reader.numEntriesPerSample()
    count           = 0
    matSum          = np.zeros( ( sample_size, sample_size ) )
    numChunks       = data_reader.numChunks()
    chunkRange      = tqdm( range( numChunks ) ) if verbose else range( numChunks )
    for chunkId in chunkRange:
        chunk       = data_reader.getNextChunk()
        matSum     += np.matmul( chunk.T, chunk, dtype=matSum.dtype )
        count      += chunk.shape[0]
    corrMat         = matSum / count
    return corrMat



#----------------------------------------------------------
#
#   Calculate Correlation Matrix 
#
#----------------------------------------------------------
def calcCorrMat( blkSize, dataSet, chunkSize=1024, maxMem='1G', verbose=False ):
    data_reader = DataReader( blkSize, dataSet, chunkSize=chunkSize, maxBufferHint=maxMem )
    return calcCorrMat_DataReader( data_reader, verbose )



#----------------------------------------------------------
#
#   Calculate Horizontal and Vertical Correlation Matrices for blocks
#
#----------------------------------------------------------
def calcCorrMats( blkWidth, blkHeight, dataSet, chunkSize=1024, maxMem='1G', verbose=False ):
    width           = blkWidth
    height          = blkHeight
    blkSize         = width * height
    data_reader     = DataReader( blkSize, dataSet, chunkSize=chunkSize, maxBufferHint=maxMem )
    hor_count       = 0
    ver_count       = 0
    hor_cmat        = np.zeros( ( width,  width  ) )
    ver_cmat        = np.zeros( ( height, height ) )
    numChunks       = data_reader.numChunks()
    chunkRange      = tqdm( range( numChunks ) ) if verbose else range( numChunks )
    for chunkId in chunkRange:
        chunk       = data_reader.getNextChunk()
        hor_chunk   = chunk.reshape( ( -1, width ) )
        ver_chunk   = chunk.reshape( ( -1, height, width ) ).swapaxes( 1, 2 ).reshape( ( -1, height ) )
        hor_cmat   += np.matmul( hor_chunk.T, hor_chunk, dtype=hor_cmat.dtype )
        ver_cmat   += np.matmul( ver_chunk.T, ver_chunk, dtype=ver_cmat.dtype )
        hor_count  += hor_chunk.shape[0]
        ver_count  += ver_chunk.shape[0]
    hor_cmat       /= hor_count
    ver_cmat       /= ver_count
    return hor_cmat, ver_cmat



#----------------------------------------------------------
#
#   Calculate Horizontal and Vertical Correlation Matrices from overall correlation matrix
#
#----------------------------------------------------------
def getSubCorrMat( corrMat, firstDim, dim ):
    if len( corrMat.shape ) != 2 or corrMat.shape[0] != corrMat.shape[1]:
        raise Exception( "Wrong correlation matrix." )
    secondDim = corrMat.shape[0] // firstDim
    if firstDim * secondDim != corrMat.shape[0]:
        raise Exception( "Impossible first dimension." )
    if dim != 0 and dim != 1:
        raise Exception( "Wrong subdimension." )
    if dim == 0:
        cmat = np.zeros( ( firstDim, firstDim ) )
        for k in range(secondDim):
            cmat += corrMat[ k*firstDim:(k+1)*firstDim, k*firstDim:(k+1)*firstDim ]
        cmat /= secondDim
    else:
        cmat = np.zeros( ( secondDim, secondDim ) )
        for k in range(firstDim):
            cmat += corrMat[ k::firstDim, k::firstDim ]
        cmat /= firstDim
    return cmat



#----------------------------------------------------------
#
#   Sort transform basis vectors in decreasing order of parameters
#
#----------------------------------------------------------
def unifyTransform( tmat, pars ):
    tmat_unique = tmat[ pars.argsort()[::-1] ]
    for k in range( tmat_unique.shape[0] ):
        if tmat_unique[k][0] < 0.:
            tmat_unique[k] *= -1.
    return tmat_unique



#----------------------------------------------------------
#
#   Sort transform basis vectors and parameters in decreasing order of parameters
#
#----------------------------------------------------------
def unifyTransformAndPars( tmat, pars ):
    idx_order   = pars.argsort()
    pars_unique = pars[ idx_order[::-1] ]
    tmat_unique = tmat[ idx_order[::-1] ]
    for k in range( tmat_unique.shape[0] ):
        if tmat_unique[k][0] < 0.:
            tmat_unique[k] *= -1.
    return tmat_unique,pars_unique



#----------------------------------------------------------
#
#   Calculate KLT for given Correlation Matrix
#
#----------------------------------------------------------
def calcKLT( corrMat ):
    eigVals,rightEigVecs = np.linalg.eig( corrMat )
    return unifyTransform( rightEigVecs.T, eigVals )



#----------------------------------------------------------
#
#   Calculate horizontal and vertical KLT for given overall Correlation Matrix
#
#----------------------------------------------------------
def calcSeparableKLTs( corrMat, firstDim ):
    kltHor = calcKLT( getSubCorrMat( corrMat, firstDim, 0 ) )
    kltVer = calcKLT( getSubCorrMat( corrMat, firstDim, 1 ) )
    return kltHor,kltVer



#----------------------------------------------------------
#
#   Calculate combined separable KLT for given Correlation Matrix
#
#----------------------------------------------------------
def calcKLTSeparable( corrMat, firstDim ):
    hor,ver = calcSeparableKLTs( corrMat, firstDim )
    cmb     = np.kron( ver, hor )
    return cmb



#----------------------------------------------------------
#
#   Approximate Transform Matrix by Separable Transforms
#
#----------------------------------------------------------
def decomposeSeparable( mat, block_width, block_height, mats_only=True ):
    #--- check first ---
    numElems = block_width * block_height
    if mat.ndim != 2 or mat.shape[0] != numElems or mat.shape[1] != numElems:
        raise Exception( "Dimension error!" )

    #--- (1) rearrange matrix ---
    subarrays_as_vectors_list = []
    for subrow in range(block_height):
        for subcol in range(block_height):
            subarray = mat[subrow*block_width:(subrow+1)*block_width,subcol*block_width:(subcol+1)*block_width]
            subarrays_as_vectors_list.append( subarray.flatten() )
    rearranged_mat = np.vstack( subarrays_as_vectors_list )
    
    #--- (2) svd and rearrange ---
    horScale    = np.sqrt( block_width  )
    verScale    = np.sqrt( block_height )
    U, D, Vtr   = np.linalg.svd( rearranged_mat, full_matrices=False )
    horMat      = Vtr[0].reshape( block_width,  block_width  ) * horScale
    verMat      = U[:,0].reshape( block_height, block_height ) * verScale
    
    #--- (3) sign correction (just for beauty) ---
    if horMat[0,0] < 0 and verMat[0,0] < 0:
        horMat *= -1
        verMat *= -1

    #--- return ---
    if mats_only:
        return  horMat,verMat
    return      horMat,verMat,D[0]/(horScale*verScale)



#----------------------------------------------------------
#
#   Map orthogonal transform to similar transform of special orthogonal group
#
#----------------------------------------------------------
def map_o_to_so( tmat ):
    def ___numEigvalsEqualToMinusOne( mat, tol=10 ):
        def __isMinusOne( val, eps ):
            absDiffRe = np.abs( np.real( val ) - 1 )
            absDiffIm = np.abs( np.imag( val ) )
            if absDiffRe < eps and absDiffIm < eps:
                return 1
            return 0
        eps = np.finfo( mat.dtype ).eps * tol
        evs = np.linalg.eigvals( mat )
        num = 0
        for ev in evs:
            num += __isMinusOne( ev, eps )
        return num
    mat             = copy.deepcopy( tmat.astype( 'float64' ) )
    numEigMinusOne  = ___numEigvalsEqualToMinusOne( mat )
    for k in range( -numEigMinusOne, 0 ):
        mat[ k ]    = -mat[ k ]
    return mat



#----------------------------------------------------------
#
#   For orthogonal matrices: Logarithm of a similar matrix of special orthogonal group
#
#----------------------------------------------------------
def logm_so( tmat ):
    mat    = map_o_to_so( tmat )
    logMat = logm( mat )
    logMat = 0.5 *  ( logMat - logMat.T )       # force symmetry (should not be required)
    logMat = np.real( logMat )                  # force real     (should not be required)
    return logMat



#----------------------------------------------------------
#
#   differential cross entropy for zero-mean Gaussian assumption (given correlation matrix)
#
#----------------------------------------------------------
def diffEntropyNormal( corrMat, tmat ):
    corrMatTrns     = np.matmul( tmat, np.matmul( corrMat, tmat.T ) )
    logGeoMeanVars  = np.log( np.diag( corrMatTrns ) ).mean()
    diffEnt         = .5 * ( 1. + ( 1. + logGeoMeanVars ) / np.log(2.) )
    return diffEnt



#----------------------------------------------------------
#
#   differential cross entropy for data set and zero-mean generalized normal assumption (given beta(s))
#
#----------------------------------------------------------
def diffEntropyGenNormal( data_reader, tmat, beta, singleScale=False, verbose=False ):
    if singleScale and np.array(beta).ndim:
        raise Exception( "diffEntropyGenNormal(): If singleScale is true, beta must be a scalar!" )
    sample_size     = tmat.shape[0]
    sumBetaPow      = np.zeros( sample_size )
    count           = 0
    numChunks       = data_reader.numChunks()
    chunkRange      = tqdm( range( numChunks ) ) if verbose else range( numChunks )
    for chunkId in chunkRange:
        chunk       = data_reader.getNextChunk()
        sumBetaPow += np.sum( np.power( np.abs( np.matmul( chunk, tmat.T ) ), beta ), axis=0 )
        count      += chunk.shape[0]
    betaMoments     = sumBetaPow / count
    if singleScale:
        betaMoments = np.mean( betaMoments )
    logMoments      = np.log( betaMoments )
    binv            = 1./beta
    components      = np.log( 2 * binv ) + gammaln( binv ) + binv * ( 1. + np.log( beta ) + logMoments )
    diffEntropy     = np.mean( components ) / np.log(2.)
    return diffEntropy



#----------------------------------------------------------
#
#   transform gain for given difference in differential entropy
#
#----------------------------------------------------------
def transformGain( diffEntDiff ):
    tgain = ( 20.0 * np.log(2.0) / np.log(10.0) ) * diffEntDiff
    return tgain



#----------------------------------------------------------
#
#   transform coefficient alphas for data set and zero-mean generalized normal assumption (given beta(s))
#
#----------------------------------------------------------
def transCoeffAlphas( data_reader, tmat, beta, verbose=False ):
    sample_size     = tmat.shape[0]
    sumBetaPow      = np.zeros( sample_size )
    count           = 0
    numChunks       = data_reader.numChunks()
    chunkRange      = tqdm( range( numChunks ) ) if verbose else range( numChunks )
    for chunkId in chunkRange:
        chunk       = data_reader.getNextChunk()
        sumBetaPow += np.sum( np.power( np.abs( np.matmul( chunk, tmat.T ) ), beta ), axis=0 )
        count      += chunk.shape[0]
    moments         = sumBetaPow / count
    alphas          = np.power( beta * moments, 1./beta )
    return alphas



#----------------------------------------------------------
#
#   transform coefficient variances for data set and zero-mean generalized normal assumption (given beta(s))
#
#----------------------------------------------------------
def transCoeffVars( data_reader, tmat, beta, verbose=False ):
    sample_size     = tmat.shape[0]
    sumBetaPow      = np.zeros( sample_size )
    count           = 0
    numChunks       = data_reader.numChunks()
    chunkRange      = tqdm( range( numChunks ) ) if verbose else range( numChunks )
    for chunkId in chunkRange:
        chunk       = data_reader.getNextChunk()
        sumBetaPow += np.sum( np.power( np.abs( np.matmul( chunk, tmat.T ) ), beta ), axis=0 )
        count      += chunk.shape[0]
    logMoments      = np.log( sumBetaPow / count )
    binv            = 1./beta
    logAlphas       = binv * ( np.log( beta ) + logMoments )
    logVars         = 2 * logAlphas + gammaln( 3 * binv ) - gammaln( binv )
    vars            = np.exp( logVars )
    return vars



#----------------------------------------------------------
#
#   transform coefficient variances for data set and zero-mean assumption
#
#----------------------------------------------------------
def transCoeffMoments( data_reader, tmat, shape, verbose=False ):
    sample_size = tmat.shape[0]
    vars        = np.zeros( sample_size )
    count       = 0
    numChunks   = data_reader.numChunks()
    chunkRange  = tqdm( range( numChunks ) ) if verbose else range( numChunks )
    for chunkId in chunkRange:
        chunk   = data_reader.getNextChunk()
        vars   += np.sum( np.power( np.abs( np.matmul( chunk, tmat.T ) ), shape ), axis=0 )
        count  += chunk.shape[0]
    vars        = vars / count
    return vars



#----------------------------------------------------------
#
#   VVC scan pattern
#
#----------------------------------------------------------
#---- pure diagonal scan without subblocks -----
def getBaseDiagScan( blockWidth, blockHeight ):
    scan = np.zeros( (blockWidth*blockHeight,2), dtype=int )
    k:int = 0
    for d in range(blockWidth+blockHeight-1):
        for x in range(d+1):
            if x<blockWidth and d-x<blockHeight:
                scan[k] = (x,d-x)
                k = k+1
    return scan
#----- diag CG scan ---
def getDiagScan( blockWidth, blockHeight, cgW=4, cgH=4 ):
    wInCG    = blockWidth // cgW
    hInCG    = blockHeight // cgH
    sizeInCG = wInCG*hInCG
    sizeOfCG = cgW*cgH
    inScan   = getBaseDiagScan( cgW, cgH )
    outScan  = getBaseDiagScan( wInCG, hInCG )
    scan     = np.zeros( blockWidth*blockHeight, dtype=int )
    k:int    = 0
    for outIdx in range(sizeInCG):
        outPos = outScan[outIdx]
        for inIdx in range(sizeOfCG):
            inPos   = inScan[inIdx]
            posx    = outPos[0]*cgW+inPos[0]
            posy    = outPos[1]*cgH+inPos[1]
            scan[k] = posy*blockWidth+posx
            k       = k+1
    return scan



#----------------------------------------------------------
#
#   Normal diagonal scan pattern (non-VVC) - without subblocks
#
#----------------------------------------------------------
def getStdDiagScan( blockWidth, blockHeight ):
    scan = np.zeros( blockWidth*blockHeight, dtype=int )
    k:int = 0
    for d in range(blockWidth+blockHeight-1):
        for x in range(d+1):
            y = d - x
            if x < blockWidth and y < blockHeight:
                scan[k] = y * blockWidth + x
                k = k+1
    return scan



#----------------------------------------------------------
#
#   convert scan to reorder matrix
#
#----------------------------------------------------------
def getReorderMatrix( scan ):
    size = scan.shape[0]
    rmat = np.zeros( (size,size) )
    for k in range(size):
        rmat[k,scan[k]] = 1
    return rmat



#----------------------------------------------------------
#
#   general inverse scan pattern
#
#----------------------------------------------------------
def getInvScan( scan ):
    size  = scan.shape[0]
    iscan = np.zeros( size, dtype=int )
    for k in range(size):
        iscan[scan[k]] = k
    return iscan





##################################################################################################################
###
###    test functions ...
###
##################################################################################################################

def _calc_transform_gains_CorrMats( corrMat, tmat_list ):
    tgains      = []
    diffEntRef  = diffEntropyNormal( corrMat, np.eye( corrMat.shape[0] ) )
    for tmat in tmat_list:
        tgains.append( transformGain( diffEntRef - diffEntropyNormal( corrMat, tmat ) ) )
    return tgains


def _calc_transform_gains_GenNormal( blkSize, data_set, tmat_list, beta=2, chunkSize=1024, maxMem='1G', verbose=False ):
    data_reader= DataReader( blkSize, data_set, chunkSize=chunkSize, maxBufferHint=maxMem )
    tgains      = []
    diffEntRef  = diffEntropyGenNormal( data_reader, np.eye( data_reader.numEntriesPerSample() ), beta, verbose=verbose )
    for tmat in tmat_list:
        diffEnt = diffEntropyGenNormal( data_reader, tmat, beta, verbose=verbose )
        tgains.append( transformGain( diffEntRef - diffEnt ) )
    return tgains


def _genDataSet( block_width, block_height, file_patterns, max_num_samples=0 ):
    bytesPerSample  = detectBytesPerSample( file_patterns )
    data_set        = DataSet( bytesPerSample, file_patterns )
    if max_num_samples:
        data_set    = data_set.restrictedSet( max_num_samples )
    return data_set


def _genTransformList( data_set, dtt_list, block_width, block_height, verbose=False ):
    blkSize         = block_width * block_height
    corrMat         = calcCorrMat( blkSize, data_set, verbose=verbose )
    trans_list      = []
    trans_list.append( [        "2D KLT", calcKLT         ( corrMat )              ] )
    trans_list.append( [ "Separable KLT", calcKLTSeparable( corrMat, block_width ) ] )
    for hdtt in dtt_list:
        for vdtt in dtt_list:
            trans_list.append( [ "(%s)x(%s)" % ( hdtt, vdtt ), createDTT2d( block_width, block_height, hdtt, vdtt ) ] )
    return trans_list


def _addTransGainToList( trans_list, data_set, beta, verbose=False ):
    tmat_list = [ item[1] for item in trans_list ]
    blkSize   = tmat_list[0].shape[0]
    if beta == 0:
        corrMat   = calcCorrMat( blkSize, data_set, verbose=verbose )
        gain_list = _calc_transform_gains_CorrMats( corrMat, tmat_list )
    else:
        gain_list = _calc_transform_gains_GenNormal( blkSize, data_set, tmat_list, beta=beta, verbose=verbose )
    for k in range( len( trans_list ) ):
        trans_list[k].append( gain_list[k] )
    return trans_list


def _print_best_transforms( header, trans_list, index, maxNumTrans=0 ):
    #----- get order according to gain ----
    gain_list       = [ item[index] for item in trans_list ]
    gain_order      = np.array( gain_list ).argsort()[::-1]
    num_trans       = len( gain_order )
    if maxNumTrans != 0 and maxNumTrans < num_trans:
        num_trans   = maxNumTrans
    
    #--- output ---
    print( "\n%s" % header )
    print( '-' * len(header) )
    for k in range( num_trans ):
        print( "%3d : %9.6f dB  --->  %s" % ( k, trans_list[gain_order[k]][index], trans_list[gain_order[k]][0] ) )
    print()





##################################################################################################################
###
###    tests
###
##################################################################################################################

def _test_transGains( block_width, block_height, file_patterns ):
    np.set_printoptions( floatmode='fixed', suppress=True, precision=4 )

    verbose         = True
    max_samples     = 1000000
    dtt_list        = [ 'identity', 'dct2', 'dct5', 'dst7' ]
    beta_list       = [ 0, 3.0, 2.0, 1.5, 1.0, 0.75 ]
    max_num_trans   = 12

    #----- calculate everything -----
    data_set        = _genDataSet( block_width, block_height, file_patterns, max_samples )
    trans_list      = _genTransformList( data_set, dtt_list, block_width, block_height, verbose=verbose )
    for beta in beta_list:
        trans_list  = _addTransGainToList( trans_list, data_set, beta=beta, verbose=verbose )

    #----- output -----
    for k in range(len(beta_list)):
        header = ( "beta = %.2f" % beta_list[k] ) if ( beta_list[k] != 0 ) else "variances"
        _print_best_transforms( header, trans_list, index=k+2, maxNumTrans=max_num_trans )


def _test_diffEntropy( block_width, block_height, file_patterns ):
    np.set_printoptions( floatmode='fixed', suppress=True, precision=4 )

    verbose         = True
    max_samples     = 1000000

    #----- prepare -----
    blkSize         = block_width * block_height
    data_set        = _genDataSet( block_width, block_height, file_patterns, max_samples )
    data_reader     = DataReader( blkSize, data_set, 1024 )
    tmat            = createDTT2d( block_width, block_height, hor='dct2', ver='dct2' )
    diffEnt_list    = []
    for beta in np.arange( 2.5, 0.0, -0.1 ):
        diffEnt_list.append( [ beta, diffEntropyGenNormal( data_reader, tmat, beta, verbose=verbose ) ] )
    print()
    for entry in diffEnt_list:
        print( "beta=%.2f  -->  %10.6f" % ( entry[0], entry[1] )  )


def _test_decomposeSeparable():
    np.set_printoptions( floatmode='fixed', suppress=True, precision=4 )
    
    #----- create combined trafo ----
    block_width     = 8
    block_height    = 8
    horTrafo        = createDTT( block_width,  'dct2' )
    verTrafo        = createDTT( block_height, 'dst7' )
    combTrafo       = np.kron( verTrafo, horTrafo )

    #----- reconstruct -----
    horRec,verRec   = decomposeSeparable( combTrafo, block_width, block_height )
    combRec         = np.kron( verRec, horRec )

    print( "hor diff: Frobenius = %.12f" % np.sqrt(np.sum(np.square(horTrafo -horRec ))))
    print( "ver diff: Frobenius = %.12f" % np.sqrt(np.sum(np.square(verTrafo -verRec ))))
    print( "cmb diff: Frobenius = %.12f" % np.sqrt(np.sum(np.square(combTrafo-combRec))))


def _test_logm():
    tmat_list = []
    tmat_list.append( createDTT2d( 4, 4, hor='dct2', ver='dct2' ) )
    tmat_list.append( createDTT2d( 4, 4, hor='dst7', ver='dst7' ) )
    tmat_list.append( createDTT2d( 4, 4, hor='dst7', ver='dct8' ) )
    tmat_list.append( createDTT2d( 4, 4, hor='dct5', ver='dct5' ) )
    for tmat in tmat_list:
        log_tmat    = logm_so( tmat )
        rec_tmat    = expm( log_tmat )
        product     = np.matmul( rec_tmat, tmat.T )
        offdiagMask = np.ones( tmat.shape ) - np.eye( tmat.shape[0] )
        offdiag     = np.linalg.norm( product * offdiagMask )
        diag        = np.diag( product )
        print()
        print( "off diag =", offdiag )
        print( "diag =", diag )


def _run_tests( block_width, block_height, file_patterns ):
    print( "------------------------------------------------------------------------------" )
    _test_transGains( block_width, block_height, file_patterns )
    print( "------------------------------------------------------------------------------" )
    _test_diffEntropy( block_width, block_height, file_patterns )
    print( "------------------------------------------------------------------------------" )
    _test_decomposeSeparable()
    print( "------------------------------------------------------------------------------" )
    _test_logm()
    print( "------------------------------------------------------------------------------" )





##################################################################################################################
###
###    main for testing (assuming certain location for data files)
###
##################################################################################################################
if __name__ == '__main__':
    block_size      = '8x8'
    data_files      = "../../newData/PDPC0_QM1_QP27/000*.dat"

    block_width     = int( block_size.split( 'x' )[ 0 ] )
    block_height    = int( block_size.split( 'x' )[ 1 ] )
    _run_tests( block_width, block_height, data_files )



