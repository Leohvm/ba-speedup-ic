

import  general.configFileParser            as      cfgParser
import  general.prediction                  as      pred
import  general.orthoTransforms             as      trans
import  numpy                               as      np
import  os
import  sys
import  datetime                            as      dt


validTrTypes    = trans.getDtt2dTypes()

CfgParameters   = {
    #==================================================
    'general'                           : [ 'general', {
    #--------------------------------------------------
        'output file'                   : [ 'results_file',         'string',       None,                                                   ],
        'block width'                   : [ 'block_width',          'int',          None,           range(2,65),                            ],
        'block height'                  : [ 'block_height',         'int',          None,           range(2,65),                            ],
        'intra predictions'             : [ 'ipred_types',          'string[]',     None,           None,                               1   ],
        'transforms'                    : [ 'trans_types',          'string[]',     None,           validTrTypes,                       1   ],
        }],
    }


def writeMatrix( outFile, mat ):
    # get integer version
    maxAbs = np.max( np.abs( mat ) )
    shift  = np.floor( np.log2( ( np.power( 2.0, 15.0 ) - 1.0 ) / maxAbs ) )
    scale  = np.power( 2.0, shift )
    mat    = mat * scale
    mat    = np.clip( np.rint( mat ), -32768, 32767 )
    # prepare writing
    matw   = np.int16(mat.shape[1])
    math   = np.int16(mat.shape[0])
    mode   = np.int8(0)
    shift  = shift.astype('int8')
    mat    = mat.astype('int16')
    # write to file
    matw.tofile( outFile )
    math.tofile( outFile )
    mode.tofile( outFile )
    shift.tofile( outFile )
    mat.tofile( outFile )



def main( cfgPathes ):

    #----- read config file(s) -----
    cfg = cfgParser.getConfig( CfgParameters, cfgPathes, printCfg=True, case_sensitive=False )
    if cfg is None:
        print( "ERROR: Configuration file(s) could not be read successfully.", file=sys.stderr )
        return 1

    #----- check and convert list of prediction modes -----
    cfg.general.ipred_types = pred.getConvertedPredSpecs( cfg.general.ipred_types )
    if cfg.general.ipred_types is None:
        print( "ERROR: One or more prediction mode specification are invalid.", file=sys.stderr )
        return 1

    #----- basic parameters ----
    bw = cfg.general.block_width
    bh = cfg.general.block_height

    #----- create prediction and transform matrixes -----
    pr_list = []
    for pt in cfg.general.ipred_types:
        pr_list.append( pred.createIPrdMat( bw, bh, pt ) )
    tr_list = []
    for tt in cfg.general.trans_types:
        tr_list.append( trans.createDTT2d( bw, bh, tt ) )

    #----- writing -----
    num_pred    = len( pr_list )
    num_trans   = len( tr_list )
    pmat_shape  = ( bw*bh, 1+2*(bw+bh) )
    tmat_shape  = ( bw*bh, bw*bh )
    magic       = np.int16(0x0815)
    blkW        = np.int16(bw)
    blkH        = np.int16(bh)
    numPred     = np.int8(num_pred)
    numTrans    = np.int8(num_trans)
    outFile     = open( cfg.general.results_file, 'wb' )
    magic.tofile( outFile )
    blkW.tofile( outFile )
    blkH.tofile( outFile )
    numPred.tofile( outFile )
    numTrans.tofile( outFile )
    for p in range(numPred):
        pmat=pr_list[p]
        if pmat.shape != pmat_shape:
            raise Exception( "shape mismatch for pred matrix" )
        writeMatrix( outFile, pmat )
        for t in range(numTrans):
            tmat=tr_list[t]
            if tmat.shape != tmat_shape:
                raise Exception( "shape mismatch for trans matrix" )
            writeMatrix( outFile, tmat )
    outFile.close()
    return 0



if __name__ == '__main__':
    scriptName  = os.path.basename( sys.argv[0] )
    cmdArgs     = sys.argv[1:]
    if len( cmdArgs ) == 0:
        print( "\nUsage:\n\n> %s (one or more config files)\n" % scriptName )
        print( "where config files look as follows:\n")
        cfgParser.printDefaultConfig( CfgParameters )
        exit( 1 )
    res = main( cmdArgs )
    exit( res )


