

import glob
import os
import sys
import io
import numpy    as np



#----------------------------------------------------------
#
#   helper function: get block size from file pattern
#
#----------------------------------------------------------
def detectBytesPerSample( filePatterns ):
    bytesPerSample = None
    if type(filePatterns) is not list:
        filePatterns= [ filePatterns ]
    fileList= []
    for fp in filePatterns:
        files = glob.glob( fp )
        if len( files ):
            fileList.extend( files )
    for path in fileList:
        if not os.path.isfile( path ):
            continue
        fileSize = os.path.getsize( path )
        if not fileSize or fileSize < 2:
            continue
        with io.open( path, 'rb' ) as stream:
            bytesPerSample = int.from_bytes(stream.read(2), byteorder='little' )
            break
    return bytesPerSample



#----------------------------------------------------------
#
#   helper class: FileChunk
#
#----------------------------------------------------------
class FileChunk():
    def __init__( self, path, firstSample, numSamples ):
        self.path           = path
        self.firstSample    = firstSample
        self.numSamples     = numSamples



#----------------------------------------------------------
#
#   general set of binary file chunks with data samples   
#
#----------------------------------------------------------
class DataSet():

    def __init__( self, bytesPerSample, filePatterns=[] ):
        self.bytesPerSample = bytesPerSample
        self.fileChunkList  = []
        self.__error_list   = []
        if type(filePatterns) is not list:
            filePatterns= [ filePatterns ]
        fileList= []
        for fp in filePatterns:
            new_files = glob.glob( fp )
            if len( new_files ) == 0:
                self.__error_list.append( "File pattern \"%s\" does not match any file." % fp )
            else:
                fileList.extend( new_files )
        fileList.sort()
        for path in fileList:
            if not os.path.isfile( path ):
                self.__error_list.append( "File \"%s\" is not a regular file." % path )
                continue
            fileSize = os.path.getsize( path )
            if not fileSize:
                self.__error_list.append( "File \"%s\" is empty." % path )
                continue
            numSamples = fileSize // self.bytesPerSample
            if not numSamples:
                self.__error_list.append( "File \"%s\" does not contain a single sample." % path )
                continue
            if numSamples * self.bytesPerSample != fileSize:
                self.__error_list.append( "File \"%s\" contains a non-integral number of samples." % path )
                continue
            self.fileChunkList.append( FileChunk( path, 0, numSamples ) )


    def failed( self ):
        return len( self.__error_list ) > 0


    def getErrors( self ):
        return self.__error_list

    
    def getBytesPerSample( self ):
        return self.bytesPerSample


    def getFileChunkList( self ):
        return self.fileChunkList


    def getNumSamples( self ):
        return DataSet.numSamplesInFileChunkList( self.fileChunkList )


    def numSamplesInFileChunkList( fileChunkList ):
        numSamples = 0
        for chunk in fileChunkList:
            numSamples += chunk.numSamples
        return numSamples


    def maxNumSamplesPerFileChunk( fileChunkList ):
        maxNumSamples = 0
        for chunk in fileChunkList:
            maxNumSamples = max( maxNumSamples, chunk.numSamples )
        return maxNumSamples


    def split( self, ratioForFirst ):
        numFileChunks       = len( self.fileChunkList )
        nextChunkId         = 0
        numTotalSamples     = DataSet.numSamplesInFileChunkList( self.fileChunkList )
        numSamplesTarget    = int( numTotalSamples * min( 1, max( 0, ratioForFirst ) ) )
        numSamplesFirst     = 0
        dataSetFirst        = DataSet( self.bytesPerSample )
        dataSetSecond       = DataSet( self.bytesPerSample )
        while numSamplesFirst < numSamplesTarget:
            currChunk       = self.fileChunkList[ nextChunkId ]
            if numSamplesFirst + currChunk.numSamples <= numSamplesTarget:
                dataSetFirst.fileChunkList.append( currChunk )
                numSamplesFirst += currChunk.numSamples
            else:
                numForFirst = numSamplesTarget - numSamplesFirst
                dataSetFirst .fileChunkList.append( FileChunk( currChunk.path, currChunk.firstSample,  numForFirst ) )
                dataSetSecond.fileChunkList.append( FileChunk( currChunk.path, currChunk.firstSample + numForFirst, currChunk.numSamples - numForFirst ) )
                numSamplesFirst += numForFirst
            nextChunkId     += 1
        while nextChunkId < numFileChunks:
            currChunk = self.fileChunkList[ nextChunkId ]
            dataSetSecond.fileChunkList.append( currChunk )
            nextChunkId     += 1
        return dataSetFirst, dataSetSecond


    def restrictedSet( self, maxTotalSamples ):
        numTotalSamples     = DataSet.numSamplesInFileChunkList( self.fileChunkList )
        if numTotalSamples <= maxTotalSamples:
            return self
        nextChunkId         = 0
        numSamples          = 0
        dataSet             = DataSet( self.bytesPerSample )
        while numSamples < maxTotalSamples:
            currChunk       = self.fileChunkList[ nextChunkId ]
            if numSamples + currChunk.numSamples <= maxTotalSamples:
                dataSet.fileChunkList.append( currChunk )
                numSamples += currChunk.numSamples
            else:
                dataSet.fileChunkList.append( FileChunk( currChunk.path, currChunk.firstSample, maxTotalSamples - numSamples ) )
                numSamples  = maxTotalSamples
            nextChunkId    += 1
        return dataSet





#----------------------------------------------
#
#   reading sample chunks from data set   
#
#----------------------------------------------
class ChunkReader():

    def __to_bytes( self, x ):
        arg     = str(x)
        if not len(arg) or arg == 'auto':
            arg = str('4f')                     # default = 4 x largest file
        scale   = 1
        suffix  = arg[ len(arg) - 1 ]
        if   suffix == 'k' or suffix == 'K':    # kBytes
            scale   = 1024
            arg     = arg[:-1]
        elif suffix == 'm' or suffix == 'M':    # MBytes
            scale   = 1024*1024
            arg     = arg[:-1]
        elif suffix == 'g' or suffix == 'G':    # GBytes
            scale   = 1024*1024*1024
            arg     = arg[:-1]
        elif suffix == 's' or suffix == 'S':    # samples
            scale   = self.bytesPerSample
            arg     = arg[:-1]
        elif suffix == 'c' or suffix == 'C':    # chunks
            scale   = self.chunkSize * self.bytesPerSample
            arg     = arg[:-1]
        elif suffix == 'e' or suffix == 'E':    # epochs
            scale   = self.numTotalSamples * self.bytesPerSample
            arg     = arg[:-1]
        elif suffix == 'f' or suffix == 'F':    # max file size
            scale   = DataSet.maxNumSamplesPerFileChunk( self.fileChunkList ) * self.bytesPerSample
            arg     = arg[:-1]
        return int( float(arg) * scale )


    def __fillReadBuffer( self ):
        #--- check for reset() ---
        if self.totalReadSamples == self.numTotalSamples:
            self.reset()
        #--- fill read buffer ---
        numSamplesToBeRead      = min( self.numTotalSamples - self.totalReadSamples, self.readBuffer.shape[0] )
        nextSamplesPosInBuffer  = 0
        while numSamplesToBeRead:
            fileChunk   = self.fileChunkList[ self.nextFileChunkId ]
            leftInFile  = fileChunk.numSamples - self.nextFileChunkSample
            numToRead   = min( numSamplesToBeRead, leftInFile )
            startPos    = ( fileChunk.firstSample + self.nextFileChunkSample ) * self.bytesPerSample
            with io.open( fileChunk.path, 'rb' ) as stream:
                newPos  = stream.seek( startPos )
                if newPos  != startPos:
                    print( "ERROR: Could only seek to file position " + str(startPos) + ".", file=sys.stderr )
                    raise Exception( "File seek error." )
                numRead = stream.readinto( self.readBuffer[ nextSamplesPosInBuffer : nextSamplesPosInBuffer + numToRead ] )
                if numRead != numToRead * self.bytesPerSample:
                    print( "ERROR: Could only read " + str(numRead) + " of " + str(numToRead * self.bytesPerSample) + " bytes.", file=sys.stderr )
                    raise Exception( "File read error." )
            if numToRead < leftInFile:
                self.nextFileChunkSample += numToRead
            else:
                self.nextFileChunkId      += 1
                self.nextFileChunkSample   = 0
            nextSamplesPosInBuffer        += numToRead
            numSamplesToBeRead            -= numToRead
        self.totalReadSamples             += nextSamplesPosInBuffer
        #----- reset variables for data extraction ---
        self.numSamplesInBuffer            = nextSamplesPosInBuffer
        self.numSamplesExtracted           = 0
        #----- shuffle elements -----
        if self.shuffle:
            self.readBuffer[:self.numSamplesInBuffer] = self.readBuffer[ self.random.permutation(self.numSamplesInBuffer) ] 


    def __init__( self, dataSet, chunkSize, maxBufferHint='auto', shuffle=False ):
        #----- set basic parameters -----
        self.bytesPerSample     = dataSet.getBytesPerSample()
        self.fileChunkList      = dataSet.getFileChunkList()
        self.chunkSize          = chunkSize
        self.shuffle            = shuffle
        self.random             = np.random.default_rng( seed=4711 )
        self.numTotalSamples    = DataSet.numSamplesInFileChunkList( self.fileChunkList )
        if self.numTotalSamples < self.chunkSize:
            print( "ERROR: Number of samples (" + str(self.numTotalSamples) + ") less than chunk size (" + str(self.chunkSize) + ").", file=sys.stderr )
            raise Exception( "Unsufficient number of samples." )
        #----- create read buffer -----
        bufferSizeInBytes       = self.__to_bytes( maxBufferHint )
        numBufferedSamples      = ( bufferSizeInBytes + self.bytesPerSample - 1 ) // self.bytesPerSample
        numBufferedChunks       = ( numBufferedSamples + self.chunkSize - 1 ) // self.chunkSize
        numBufferedSamples      = numBufferedChunks * self.chunkSize
        numBufferedSamples      = min( numBufferedSamples, self.numTotalSamples )
        self.readBuffer         = np.zeros( ( numBufferedSamples, self.bytesPerSample ), dtype=np.uint8 )
        #----- split file chunks for small buffer sizes (allows better random reordering) -----
        if shuffle:
            nomFileChunkSize    = max( 1, numBufferedChunks // 10 ) * self.chunkSize     # buffering at least 10 file chunks
            self.fileChunkList  = self.__split_file_chunks( self.fileChunkList, nomFileChunkSize )
        #----- reset read parameters ----
        self.reset()


    def __split_file_chunks( self, fileChunkList, maxSamplesPerChunk ):
        newFileChunkList = []
        for fileChunk in fileChunkList:
            numTotalSamples = fileChunk.numSamples
            numChunks       = ( numTotalSamples + maxSamplesPerChunk - 1 ) // maxSamplesPerChunk
            samplesPerChunk = ( numTotalSamples + numChunks - 1 ) // numChunks
            numAdded        = 0
            while numAdded < numTotalSamples:
                newSamples  = min( samplesPerChunk, numTotalSamples - numAdded )
                newFileChunkList.append( FileChunk( fileChunk.path, fileChunk.firstSample + numAdded, newSamples ) )
                numAdded   += newSamples
        return newFileChunkList


    def reset( self ):
        #----- variables for data reading -----
        self.totalReadSamples     = 0     # total number of read samples after reset
        self.nextFileChunkId      = 0     # next file chunk to read samples from
        self.nextFileChunkSample  = 0     # next sample to read from file chunk given by chunk id
        #----- variables for data extraction ---
        self.numSamplesInBuffer   = 0     # number of samples in read buffer
        self.numSamplesExtracted  = 0     # number of samples already extracted from read buffer
        #----- shuffle file list -----
        if self.shuffle:
            self.random.shuffle( self.fileChunkList )


    def numBytesPerSample( self ):
        return self.numBytesPerSample
    

    def numChunks( self, fullChunksOnly=False ):
        if fullChunksOnly:
            return ( self.numTotalSamples // self.chunkSize )
        return   ( ( self.numTotalSamples + self.chunkSize - 1 ) // self.chunkSize )
   

    def getNextChunk( self, fullChunksOnly=False ):
        #--- check whether read buffer has to be filled ---
        minChunkSize                = self.chunkSize if fullChunksOnly else 1
        samplesLeftInBuffer         = self.numSamplesInBuffer - self.numSamplesExtracted
        if samplesLeftInBuffer < minChunkSize:
            self.__fillReadBuffer()
            samplesLeftInBuffer     = self.numSamplesInBuffer - self.numSamplesExtracted
        #--- return next chunk ---
        startSample                 = self.numSamplesExtracted
        chunkSize                   = min( self.chunkSize, samplesLeftInBuffer )
        self.numSamplesExtracted += chunkSize
        return self.readBuffer[ startSample : startSample + chunkSize ]





#----------------------------------------------
#
#   simple data reader for int16 (ignoring contexts)   
#
#----------------------------------------------
class DataReader():
    def __init__( self, dataSize, dataSet, chunkSize, maxBufferHint='auto', shuffle=False ):
        self.__datSize  = dataSize
        self.__begData  = 2
        self.__endData  = self.__begData + 2*self.__datSize
        self.__reader   = ChunkReader(dataSet, chunkSize, maxBufferHint, shuffle)
    def reset( self ):
        self.__reader.reset()
    def numEntriesPerSample( self ):
        return self.__datSize
    def numChunks( self, fullChunksOnly=False ):
        return self.__reader.numChunks(fullChunksOnly)
    def getNextChunk( self, fullChunksOnly=False ):
        chunk= self.__reader.getNextChunk(fullChunksOnly)
        data = np.frombuffer(chunk[::,self.__begData:self.__endData].tobytes(), dtype=np.int16 ).reshape((chunk.shape[0],self.__datSize))
        return data




#----------------------------------------------
#
#   reading data from results file   
#
#----------------------------------------------
def loadDataSet( res_file ):
    if not len( res_file ):
        return None,-1
    set_id = -1
    if not os.path.isfile( res_file ):
        res_data_list = res_file.split( '#' )
        if len( res_data_list ) < 2:
            pass
        else:
            try:
                set_id = int( res_data_list[-1] )
            except:
                set_id = -1
            else:
                res_file = '#'.join( res_data_list[:-1] )
    if not os.path.isfile( res_file ):
        return None,-1    
    if set_id < -1:
        num_sets = 0
        with open( res_file, 'rb' ) as file:
            ok = True
            while ok:
                try:
                    dataArray = np.load( file, allow_pickle=True )
                except BaseException:
                    ok = False
                else:
                    num_sets += 1
        set_id += num_sets
        if set_id < 0:
            return None,-1
    loaded_set  = -1
    loaded_data = None
    with open( res_file, 'rb' ) as file:
        ok = True
        while ok and ( loaded_set != set_id or set_id == -1 ):
            try:
                dataArray = np.load( file, allow_pickle=True )
            except BaseException:
                ok = False
            else:
                loaded_data  = dataArray.tolist()
                loaded_set  += 1
    if set_id == -1:
        set_id = loaded_set
    if loaded_set == -1 or loaded_set != set_id:
        return None,-1
    return loaded_data,loaded_set

