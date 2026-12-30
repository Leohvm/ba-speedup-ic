
import os
import sys
import copy
import numpy                as      np
import math                 as      math



#----------------------------------------------------------
#
#   apply 2d PDPC to a given prediction matrix
#
#----------------------------------------------------------
def applyPDPC_dc_planar( blkW, blkH, matrix ):
    brdSize = 1 + 2 * blkW + 2 * blkH
    top     = 1
    left    = 1 + 2 * blkW
    pScale  = np.floor( np.log2( blkW ) ).astype( int ) - 2
    pScale += np.floor( np.log2( blkH ) ).astype( int ) - 2
    pScale  = ( pScale + 2 ) >> 2
    for y in range(blkH):
        wT  = ( 32 >> min( [ ( y << 1 ) >> pScale, 31 ] ) ) / 64.0
        for x in range(blkW):
            k   = y * blkW + x
            wL  = ( 32 >> min( [ ( x << 1 ) >> pScale, 31 ] ) ) / 64.0
            for b in range(brdSize):
                matrix[k,b]  *= ( 1.0 - wT - wL )
            matrix[k,y+left] += wL
            matrix[k,x+top]  += wT
    return  matrix



#----------------------------------------------------------
#
#   apply 1d PDPC to a given prediction matrix (mainly vertical)
#
#----------------------------------------------------------
def applyPDPC_angular( prdW, prdH, matrix, predSlope32 ):
    #----- check minimum block size -----
    if prdW < 4 or prdH < 4:
        return matrix
    #----- no PDPC for prediction from top-left -----
    if predSlope32 < 0:
        return matrix
    #----- exact vertical prediction ----
    if predSlope32 == 0:
        scale   = np.rint( np.floor(np.log2(prdW)) + np.floor(np.log2(prdH)) - 2 ).astype( int ) >> 2
        brdSize = 1 + 2 * prdW + 2 * prdH
        corner  = 0
        numX    = np.minimum( 3<<scale, prdW )
        for y in range(prdH):
            left= 1 + 2 * prdW + y
            for x in range(numX):
                k  = y * prdW + x
                wL = ( 32 >> ( ( x << 1 ) >> scale ) ) / 64.0
                matrix[k,corner] -= wL
                matrix[k,left]   += wL
        return matrix
    #----- angular prediction (from top-right) ----
    absInvSlope512  = np.rint( 512.0 / abs(predSlope32 / 32.0) ).astype( int ) if predSlope32 else 0
    scale           = np.floor(np.log2(prdH)) - (np.floor(np.log2(3*absInvSlope512-2)-8))
    scale           = np.rint( np.minimum( scale, 2 ) ).astype( int )
    if scale < 0:
        return matrix
    brdSize = 1 + 2 * prdW + 2 * prdH
    topLeft = 1 + 2 * prdW
    numX    = np.minimum( 3<<scale, prdW )
    for y in range(prdH):
        absInvSlope512Sum = 256
        for x in range(numX):
            absInvSlope512Sum += absInvSlope512
            k       = y * prdW + x
            wL      = ( 32 >> ( ( x << 1 ) >> scale ) ) / 64.0
            left    = topLeft + (absInvSlope512Sum >> 9)
            for b in range(brdSize):
                matrix[k,b] *= ( 1.0 - wL )
            matrix[k,left]  += wL
    return matrix



#----------------------------------------------------------
#
#   prediction matrix for DC prediction
#
#----------------------------------------------------------
def createDC( blkW, blkH, pdpc ):
    blkSize = blkW * blkH
    brdSize = 1 + 2 * blkW + 2 * blkH
    matrix  = np.zeros( ( blkSize, brdSize ) )
    dcVal   = 1.0 / ( blkW + blkH )
    begTop  = 1
    endTop  = begTop  + blkW
    begLeft = endTop  + blkW
    endLeft = begLeft + blkH
    matrix[::,begTop:endTop]   = dcVal
    matrix[::,begLeft:endLeft] = dcVal
    if pdpc:
        matrix = applyPDPC_dc_planar( blkW, blkH, matrix )
    return matrix



#----------------------------------------------------------
#
#   add reference sample filtering
#
#----------------------------------------------------------
def addRefFiltering( blkW, blkH, pmat ):
    brdSize = 1 + 2 * blkW + 2 * blkH
    topLeft = 0;
    begTop  = 1;
    endTop  = begTop  + 2 * blkW - 1;
    begLeft = endTop  + 1;
    endLeft = begLeft + 2 * blkH - 1;
    rmat    = np.zeros( ( brdSize, brdSize ) )
    # top left
    rmat[topLeft,topLeft]   = 0.5
    rmat[topLeft,begTop]    = 0.25
    rmat[topLeft,begLeft]   = 0.25
    # top
    for x in range(begTop,endTop):
        rmat[x,x-1]         = 0.25
        rmat[x,x]           = 0.5
        rmat[x,x+1]         = 0.25
    rmat[endTop,endTop]     = 1.0
    # left
    rmat[begLeft,topLeft]   = 0.25
    rmat[begLeft,begLeft]   = 0.5
    rmat[begLeft,begLeft+1] = 0.25
    for y in range(begLeft+1,endLeft):
        rmat[y,y-1]         = 0.25
        rmat[y,y]           = 0.5
        rmat[y,y+1]         = 0.25
    rmat[endLeft,endLeft]   = 1.0
    # multiply
    mat = np.matmul( pmat, rmat )
    return mat



#----------------------------------------------------------
#
#   prediction matrix for planar prediction
#
#----------------------------------------------------------
def createPln( blkW, blkH, pdpc ):
    blkSize     = blkW * blkH
    brdSize     = 1 + 2 * blkW + 2 * blkH
    matrix      = np.zeros( ( blkSize, brdSize ) )
    top         = 1
    topRight    = top      + blkW
    left        = topRight + blkW
    botLeft     = left     + blkH
    for y in range(blkH):
        for x in range(blkW):
            z = y * blkW + x
            matrix[z,top+x]     = ( blkH - 1 - y ) / ( 2 * blkH )
            matrix[z,topRight]  = (        1 + x ) / ( 2 * blkW )
            matrix[z,left+y]    = ( blkW - 1 - x ) / ( 2 * blkW )
            matrix[z,botLeft]   = (        1 + y ) / ( 2 * blkH )
    if pdpc:
        matrix = applyPDPC_dc_planar( blkW, blkH, matrix )
    if blkSize > 32:
        matrix = addRefFiltering( blkW, blkH, matrix )
    return matrix



#----------------------------------------------------------
#
#   swap border (above <-> left)
#
#----------------------------------------------------------
def swap_border( blkW, blkH ):
    w           = 2 * blkW
    h           = 2 * blkH
    brdSize     = 1 + w + h
    matrix      = np.zeros( ( brdSize, brdSize ) )
    matrix[0,0] = 1
    for y in range(1,h+1):
        matrix[y,y+w] = 1
    for x in range(1,w+1):
        matrix[x+h,x] = 1
    return matrix



#----------------------------------------------------------
#
#   swap block (above <-> left)
#
#----------------------------------------------------------
def swap_block( blkW, blkH ):
    blkSize = blkW * blkH
    matrix  = np.zeros( ( blkSize, blkSize ) )
    for y in range(blkH):
        for x in range(blkW):
            matrix[y * blkW + x, x * blkH + y] = 1
    return matrix



#----------------------------------------------------------
#
#   swap prediction (vertical -> horiontal)
#
#----------------------------------------------------------
def swap_prediction( blkW, blkH, matrix ):
    preSwap  = swap_border( blkW, blkH )
    postSwap = swap_block ( blkW, blkH )
    matrix   = np.matmul( postSwap, np.matmul( matrix, preSwap ) )
    return matrix



#----------------------------------------------------------
#
#   border to virtual border
#
#----------------------------------------------------------
def border_to_virt_border( prdW, prdH, predSlope32, vbrdSize, vbrdCntr ):
    brdSize = 1 + 2 * prdW + 2 * prdH
    topLeft = 1 + 2 * prdW
    matrix  = np.zeros( ( vbrdSize, brdSize ) )
    # directly above
    for k in range(1+2*prdW):
        matrix[vbrdCntr+k,k] = 1.0
    if predSlope32 < 0:
        # copy left -> above left
        absInvSlope512 = np.rint( 512.0 / abs(predSlope32 / 32.0) ).astype( int ) if predSlope32 else 0
        for k in range(-prdH,0):
            y = (256-k*absInvSlope512)>>9
            y = np.minimum( y, prdH )
            s = topLeft + (y - 1) if y > 0 else 0 
            matrix[vbrdCntr+k,s] = 1.0
    else:
        # extend rigth border
        last = 2*prdW
        for k in range(1+2*prdW,vbrdSize-vbrdCntr):
            matrix[vbrdCntr+k,last] = 1.0
    return matrix



#----------------------------------------------------------
#
#   directional prediction from virtual border
#
#----------------------------------------------------------
def dir_pred_from_virt_border( prdW, prdH, predSlope32, vbrdSize, vbrdCntr, interpolate ):
    stdFilter = np.matrix( [
        [  0, 64,  0,  0 ],
        [ -1, 63,  2,  0 ],
        [ -2, 62,  4,  0 ],
        [ -2, 60,  7, -1 ],
        [ -2, 58, 10, -2 ],
        [ -3, 57, 12, -2 ],
        [ -4, 56, 14, -2 ],
        [ -4, 55, 15, -2 ],
        [ -4, 54, 16, -2 ],
        [ -5, 53, 18, -2 ],
        [ -6, 52, 20, -2 ],
        [ -6, 49, 24, -3 ],
        [ -6, 46, 28, -4 ],
        [ -5, 44, 29, -4 ],
        [ -4, 42, 30, -4 ],
        [ -4, 39, 33, -4 ],
        [ -4, 36, 36, -4 ],
        [ -4, 33, 39, -4 ],
        [ -4, 30, 42, -4 ],
        [ -4, 29, 44, -5 ],
        [ -4, 28, 46, -6 ],
        [ -3, 24, 49, -6 ],
        [ -2, 20, 52, -6 ],
        [ -2, 18, 53, -5 ],
        [ -2, 16, 54, -4 ],
        [ -2, 15, 55, -4 ],
        [ -2, 14, 56, -4 ],
        [ -2, 12, 57, -3 ],
        [ -2, 10, 58, -2 ],
        [ -1,  7, 60, -2 ],
        [  0,  4, 62, -2 ],
        [  0,  2, 63, -1 ],
        ] ) / 64.0
    smoothFilter = np.zeros( ( 32, 4 ) )
    for df in range(32):
        smoothFilter[df,0] = (16-(df>>1)) / 64.0
        smoothFilter[df,1] = (32-(df>>1)) / 64.0
        smoothFilter[df,2] = (16+(df>>1)) / 64.0
        smoothFilter[df,3] =     (df>>1)  / 64.0
    interpolFilter = smoothFilter if interpolate else stdFilter

    intSlope    = ( ( abs(predSlope32) & 31 ) == 0 )
    matrix      = np.zeros( ( prdW*prdH, vbrdSize ) )
    deltaPos32  = 0
    for y in range(prdH):
        deltaPos32 += predSlope32
        deltaPosInt = deltaPos32 >> 5
        deltaPhase  = deltaPos32 & 31
        for x in range(prdW):
            des = y * prdW + x
            src = vbrdCntr + x + 1 + deltaPosInt
            if intSlope:
                matrix[des,src] = 1.0
            else:
                matrix[des,src-1] = interpolFilter[ deltaPhase, 0 ]
                matrix[des,src  ] = interpolFilter[ deltaPhase, 1 ]
                matrix[des,src+1] = interpolFilter[ deltaPhase, 2 ]
                matrix[des,src+2] = interpolFilter[ deltaPhase, 3 ]
    return matrix







#----------------------------------------------------------
#
#   prediction matrix for angular prediction
#
#----------------------------------------------------------
def createAng( blkW, blkH, angle, pdpc ):
    """
    angle is in degrees (for square blocks: range -45..135) as follows:

            90
            |
            |
            v
    0 ----->
    """
    
    #----- clip to valid range -----
    minAngle    = np.arctan2( -blkH, blkW ) / np.pi * 180.0
    maxAngle    = minAngle + 180.0
    angle       = np.clip( angle, minAngle, maxAngle )
    
    #----- determine some key parameters -----
    # map to vertical prediction range
    if angle >= 45.0:
        is_vertical = True
        angle       = angle - 90.0
        prdW, prdH  = blkW, blkH
    else:
        is_vertical = False
        angle       = -angle
        prdW, prdH  = blkH, blkW
    # get slope
    angleRadAbs     = abs(angle/180.0*np.pi)
    angleSign       = -1 if angle<0.0 else 1
    predSlope32     = np.rint( angleSign * np.clip( np.tan( angleRadAbs ) * 32, 0, 1024 ) ).astype( int )
    # set reference filtering and interpolation
    refFiltering    = False
    interpolate     = False
    refFiltThresArr = [ 1024, 1024, 1024, 26, 2, 0, 0, 0 ]
    log2Size        = ( np.floor(np.log2(prdH)).astype(int) + np.floor(np.log2(prdH)).astype(int) ) >> 1
    if abs(predSlope32) > refFiltThresArr[log2Size]:
        refFiltering= ( ( abs(predSlope32) & 31 ) == 0 )
        interpolate = not refFiltering
    # determine size of virtual border
    vbrdSize        = prdH + 1 + 2 * prdW + 4
    vbrdCntr        = prdH + 1

    #----- main prediction -----
    vbrdMat     = border_to_virt_border     ( prdW, prdH, predSlope32, vbrdSize, vbrdCntr )
    dirPrdMat   = dir_pred_from_virt_border ( prdW, prdH, predSlope32, vbrdSize, vbrdCntr, interpolate )
    pmat        = np.matmul( dirPrdMat, vbrdMat )

    #----- add pdpc -----
    if pdpc:
        pmat = applyPDPC_angular( prdW, prdH, pmat, predSlope32 )

    #----- swap prediction for non-vertical modes -----
    if not is_vertical:
        pmat = swap_prediction( blkW, blkH, pmat )

    #----- reference filtering -----
    if refFiltering:
        pmat = addRefFiltering( blkW, blkH, pmat )

    #----- return prediction matrix -----
    return pmat





#----------------------------------------------------------
#
#   converting prediction specifications
#
#----------------------------------------------------------
def getConvertedPredSpecs( plist, with_pred_type=False ):
    err_list = []
    ipreds   = []
    for pred in plist:
        org_prd  = pred
        pre,post = '',''
        if pred.endswith('+pdpc'):
            post = '+pdpc'
            pred = '+'.join(pred.split('+')[0:-1])
        if with_pred_type:
            if pred.startswith('full:') or pred.startswith('fix:'):
                _t   = pred.split(':')
                pre  = _t[0]+':'
                pred = ':'.join(_t[1:])
            else:
                err_list.append("Invalid prefix in intra mode specification \"%s\"." % org_prd)
                continue
        if pred == 'planar' or pred == 'dc':
            ipreds.append( pre+pred+post )
            continue
        if not pred.startswith('ang'):
            err_list.append("Invalid mode in intra mode specification \"%s\"." % org_prd)
            continue
        x = pred[3:].split(':')
        if len(x) == 1:
            ipreds.append( pre+x[0]+post )
            continue
        if len(x) != 3:
            err_list.append("Invalid angular mode list in intra mode specification \"%s\"." % org_prd)
            continue
        try:
            first = float(x[0])
            last  = float(x[1])
            num   = int(x[2])
        except:
            err_list.append("Invalid angular mode list in intra mode specification \"%s\"." % org_prd)
            continue
        if num < 2 or first == last:
            err_list.append("Invalid angular mode list in intra mode specification \"%s\"." % org_prd)
            continue
        for k in range(num):
            ang = first + k*(last-first)/(num-1)
            ipreds.append( pre+str(ang)+post )
    if len(err_list):
        for err in err_list:
            print("ERROR:", err)
        ipreds=None
    return ipreds


#----------------------------------------------------------
#
#   prediction matrices
#
#----------------------------------------------------------
def createIPrdMat( blkW, blkH, type ):
    org_type = type
    pdpc     = False
    if type.endswith('+pdpc'):
        pdpc = True
        type = '+'.join(type.split('+')[0:-1])
    if type == 'dc':
        return createDC( blkW, blkH, pdpc )
    if type == 'planar':
        return createPln( blkW, blkH, pdpc )
    try:
        angle = float(type)
    except:
        print( "ERROR: createIPrdMat(): Unknown prediction type \"%s\"." % org_type, file=sys.stderr )
        raise
    return createAng( blkW, blkH, angle, pdpc )

