
import configparser
import os
import sys


#--------------------------------------------------------------------------------
#
#   class ConfigReader:  base class for reading configuration files
#
#--------------------------------------------------------------------------------
class ConfigReader():

    def __setString( self, name, value, choices ):
        try:
            value = value.strip().strip( '\"' ).strip( '\'' )
        except:
            self.errors.append( "Value \"%s\" for string parameter \"%s\" is not valid." % ( value, name ) )
            return None
        if choices is not None:
            if type( choices ) is not list:
                self.errors.append( "Specified choices \"%s\" for string parameter \"%s\" are invalid." % ( choices, name ) )
                return None
            if len( choices ) == 0:
                self.errors.append( "Specified choices \"%s\" for string parameter \"%s\" are empty." % ( choices, name ) )
                return None
            if len( choices ) == 1:
                self.errors.append( "Specified choices \"%s\" for string parameter \"%s\" consist of a single element." % ( choices, name ) )
                return None
            numNonString = 0
            for choiceVal in choices:
                if type( choiceVal ) is not str:
                    numNonString += 1
            if numNonString:
                self.errors.append( "Specified choices \"%s\" for string parameter \"%s\" include %d non-string values." % ( choices, name, numNonString ) )
                return None
            if value not in choices:
                self.errors.append( "Value \"%s\" for string parameter \"%s\" is outside the allowed set \"%s\"." % ( value, name, choices ) )
                return None
        return value


    def __setFloat( self, name, value, choices ):
        try:
            value = float( value )
        except:
            self.errors.append( "Value \"%s\" for float parameter \"%s\" is not a valid floating point value." % ( value, name ) )
            return None
        if choices is not None:
            choiceError = False
            if type( choices ) is not list or len( choices ) != 2:
                choiceError = True
            if not choiceError:
                try:
                    minVal = float( choices[0] )
                    maxVal = float( choices[1] )
                except:
                    choiceError = True
            if choiceError or minVal >= maxVal:
                self.errors.append( "Specified choices \"%s\" for float parameter \"%s\" is not a valid [min,max] list." % ( choices, name ) )
                return None
            if value < minVal or value > maxVal:
                self.errors.append( "Value \"%s\" for float parameter \"%s\" is outside the allowed range [%s,%s]." % ( value, name, minVal, maxVal ) )
                return None
        return value


    def __setInt( self, name, value, choices ):
        try:
            value = int( value )
        except:
            self.errors.append( "Value \"%s\" for int parameter \"%s\" is not a valid integer value." % ( value, name ) )
            return None
        if choices is not None:
            if type( choices ) is not list and type( choices ) is not range:
                self.errors.append( "Specified choices \"%s\" for int parameter \"%s\" are invalid." % ( choices, name ) )
                return None
            if len( choices ) == 0:
                self.errors.append( "Specified choices \"%s\" for int parameter \"%s\" are empty." % ( choices, name ) )
                return None
            if len( choices ) == 1:
                self.errors.append( "Specified choices \"%s\" for int parameter \"%s\" consist of a single element." % ( choices, name ) )
                return None
            if type( choices ) is list:
                numNonInt = 0
                for choiceVal in choices:
                    if type( choiceVal ) is not int:
                        numNonInt += 1
                if numNonInt:
                    self.errors.append( "Specified choices \"%s\" for int parameter \"%s\" include %d non-integer values." % ( choices, name, numNonInt ) )
                    return None
            if value not in choices:
                self.errors.append( "Value \"%s\" for int parameter \"%s\" is outside the allowed set \"%s\"." % ( value, name, choices ) )
                return None
        return value


    def __setBool( self, name, value, choices ):
        if choices is not None:
            self.errors.append( "Choices \"%s\" for bool parameter \"%s\" specified." % ( choices, name ) )
            return None
        setTrue     = [ 'true',  'yes', 'on',  '1' ]
        setFalse    = [ 'false', 'no',  'off', '0' ]
        isTrue      = False
        isFalse     = False
        try:
            if str( value ).lower() in setTrue:
                isTrue  = True
            elif str( value ).lower() in setFalse:
                isFalse = True
        except:
            pass
        if not isTrue and not isFalse:
            self.errors.append( "Value \"%s\" for boolean parameter \"%s\" is invalid." % ( value, name ) )
            return None
        return isTrue


    def __setValue( self, valtype, name, value, choices, optionCounts=None ):
        if optionCounts is not None:
            self.errors.append( "Restriction on number of elements \"%s\" for non-list (%s) parameter \"%s\" specified." % ( optionCounts, valtype, name ) )
            return None
        if valtype == 'string':
            return self.__setString ( name, value, choices )
        if valtype == 'float':
            return self.__setFloat  ( name, value, choices )
        if valtype == 'int':
            return self.__setInt    ( name, value, choices )
        if valtype == 'bool':
            return self.__setBool   ( name, value, choices )
        self.errors.append( "Unsupported type \"%s\" for parameter \"%s\" specified." % ( valtype, name ) )
        return None


    def __setList( self, valtype, name, value, choices, optionCounts ):
        if type( value ) is not list:
            if type( value ) is str:
                value   = value.strip().strip( '\"' ).strip( '\'' )
                values  = value.split()
            else:
                self.errors.append( "Unsupported value \"%s\" for list parameter \"%s\" specified." % ( value, name ) )
                return None
        else:
            values = value
        numErrElems = 0
        for k in range( len( values ) ):
            convElem = self.__setValue( valtype, "%s[%d]" % ( name, k ), values[k], choices )
            if convElem is None:
                numErrElems += 1
            else:
                values[k] = convElem
        if numErrElems:
            self.errors.append( "Values \"%s\" for %s list parameter \"%s\" include %d non-supported values." % ( value, valtype, name, numErrElems ) )
            return None
        numValues = len( values )
        if type( optionCounts ) is int:
            if numValues < optionCounts:
                self.errors.append( "Number (%d) of values \"%s\" for list parameter \"%s\" must be greater than or equal to %d." % ( numValues, value, name, optionCounts ) )
                return None
        elif type( optionCounts ) is list or type( optionCounts ) is range:
            if len( optionCounts ) == 0:
                self.errors.append( "Specified size restriction \"%s\" for list parameter \"%s\" is empty." % ( optionCounts, name ) )
                return None
            if type( optionCounts ) is list:
                numNonInt = 0
                for count in optionCounts:
                    if type( count ) is not int:
                        numNonInt += 1
                if numNonInt:
                    self.errors.append( "Specified size restriction  \"%s\" for list parameter \"%s\" include %d non-integer values." % ( optionCounts, name, numNonInt ) )
                    return None
            if numValues not in optionCounts:
                self.errors.append( "Number (%d) of values \"%s\" for list parameter \"%s\" must be in %s." % ( numValues, value, name, optionCounts ) )
                return None
        elif optionCounts is not None:
            self.errors.append( "Specified size requirements \"%s\" for list parameter \"%s\" are invalid." % ( optionCounts, name ) )
            return None
        return values


    def __check_and_set( self, cfgPars, cfgParser=None ):
        class Struct():
            pass
        self.cfg = Struct() if cfgParser is not None else None
        removed_options=[]
        for sectionName in list( cfgPars ):
            section     = cfgPars[ sectionName ]
            if type( section ) is not list:
                section = [ section ]
            sectionSize = len(section)
            sectionAttr = section[0] if sectionSize > 1 else sectionName
            sectionData = section[1] if sectionSize > 1 else section[0]
            if cfgParser is not None:
                setattr( self.cfg, sectionAttr, Struct() )
            for optionName in list( sectionData ):
                option          = sectionData[ optionName ]
                optionSize      = len( option )
                optionAttr      = option[0] if optionSize > 0 else optionName
                optionType      = option[1] if optionSize > 1 else 'string'
                optionDefault   = option[2] if optionSize > 2 else None
                optionChoices   = option[3] if optionSize > 3 else None
                optionCounts    = option[4] if optionSize > 4 else None
                if cfgParser is not None:
                    optionVal   = cfgParser.get( sectionName, optionName, fallback=optionDefault )
                    if optionVal is None:
                        self.errors.append( "Option \"%s.%s\" required, but not specified in given config files." % ( sectionName, optionName ) )
                        continue
                else:
                    optionVal   = optionDefault
                if optionVal is not None:
                    if len( optionType ) > 2 and optionType[-2:] == '[]':
                        listType    = optionType[:-2]
                        optionVal   = self.__setList ( listType,   "%s.%s" % (sectionName, optionName), optionVal, optionChoices, optionCounts )
                    else:
                        optionVal   = self.__setValue( optionType, "%s.%s" % (sectionName, optionName), optionVal, optionChoices, optionCounts )
                if cfgParser is not None:
                    setattr( getattr( self.cfg, sectionAttr), optionAttr, optionVal )
                    if cfgParser.has_section( sectionName ):
                        if self.case_sensitive:
                            removed_options.append( "%s.%s" % ( sectionName, optionName ) )
                        else:
                            removed_options.append( "%s.%s" % ( sectionName, optionName.lower() ) )
                if optionVal is None:
                    continue
        if cfgParser is not None:
            for sectionName in cfgParser.sections():
                for optionName in cfgParser.options( sectionName ):
                    option = "%s.%s" % ( sectionName, optionName )
                    if option not in removed_options:
                        self.errors.append( "Unsupported option \"%s\" specified in given config files." % option )
        if len( self.errors ):
            return None
        return cfgPars


    def __init__( self, cfgPars, caseSensitive=False ):
        self.errors         = []
        self.case_sensitive = caseSensitive
        self.cfgPars        = self.__check_and_set( cfgPars )


    def isValid( self ):
        if self.cfgPars is None:
            return False
        return True


    def getErrors( self ):
        return self.errors


    def clearErrors( self ):
        self.errors = []


    def parseConfigs( self, cfgPathes ):
        if self.cfgPars is None:
            self.errors.append( "Config parser was not initialized successfully." )
            return None
        if type( cfgPathes ) is not list:
            cfgPathes = [ cfgPathes ]
        if len( cfgPathes ) == 0:
            self.errors.append( "Empty list of config files given." )
            return None
        cfgParser = configparser.ConfigParser( delimiters=('=',':'), comment_prefixes='#', inline_comment_prefixes=None, 
                                               strict=True, empty_lines_in_values=False, default_section=None, 
                                               interpolation=configparser.ExtendedInterpolation() )
        if self.case_sensitive:
            cfgParser.optionxform = lambda option: option
        parseErr  = False
        for cfgPath in cfgPathes:
            try:
                cfgParser.read_file( open( cfgPath ) )
            except:
                self.errors.append( "Could not read config file \"%s\"." % cfgPath )
                parseErr = True
        if parseErr:
            return None
        parseRes = self.__check_and_set( self.cfgPars, cfgParser )
        if parseRes is None:
            return None
        return self.cfg


    def printCfg( self, cfg=None, useDefaults=False, log=None ):
        if cfg is None:
            cfg = self.cfg
        if cfg is None:
            useDefaults  = True
        maxLenOptionName = 0
        for sectionName in list( self.cfgPars ):
            section     = self.cfgPars[ sectionName ]
            if type( section ) is not list:
                section = [ section ]
            sectionSize = len(section)
            sectionData = section[1] if sectionSize > 1 else section[0]
            for optionName in list( sectionData ):
                lenOptionName = len( optionName )
                if lenOptionName > maxLenOptionName:
                    maxLenOptionName = lenOptionName
        optionFormat = "%%-%ds : %%s" % maxLenOptionName
        firstSection = True
        for sectionName in list( self.cfgPars ):
            section     = self.cfgPars[ sectionName ]
            if type( section ) is not list:
                section = [ section ]
            sectionSize = len(section)
            sectionAttr = section[0] if sectionSize > 1 else sectionName
            sectionData = section[1] if sectionSize > 1 else section[0]
            if not firstSection:
                print( "" )
            firstSection = False
            print( "[%s]" % sectionName )
            for optionName in list( sectionData ):
                option          = sectionData[ optionName ]
                optionSize      = len( option )
                optionAttr      = option[0] if optionSize > 0 else optionName
                optionDefault   = option[2] if optionSize > 2 else None
                optionValue     = None
                if not useDefaults:
                    optionValue = getattr( getattr( cfg, sectionAttr), optionAttr )
                elif optionDefault is not None:
                    optionValue = optionDefault
                if type( optionValue ) is list:
                    valueList   = optionValue
                    optionValue = ""
                    for value in valueList:
                        if len( optionValue):
                            optionValue += " "
                        optionValue += str( value )
                if type( optionValue ) is str and len( optionValue ) == 0:
                    optionValue = "\"\""
                if optionValue is None:
                    optionValue = "[ REQUIRED PARAMETER ]"
                print( optionFormat % ( optionName, optionValue ) )
        print( "" )





#--------------------------------------------------------------------------------
#
#   getConfig():  main function for reading configuration files
#
#--------------------------------------------------------------------------------
def getConfig( cfgPars, cfgPathes, printCfg=False, case_sensitive=False ):
    cfgReader = ConfigReader( cfgPars, case_sensitive )
    if not cfgReader.isValid():
        print( "Errors while initialising config reader:", file=sys.stderr )
        for err in cfgReader.getErrors():
            print( "  --> %s" % err, file=sys.stderr )
        return None
    cfg = cfgReader.parseConfigs( cfgPathes )
    if cfg is None:
        print( "Errors while reading config files:", file=sys.stderr )
        for err in cfgReader.getErrors():
            print( "  --> %s" % err, file=sys.stderr )
        return None
    if printCfg:
        cfgReader.printCfg()
    return cfg



#--------------------------------------------------------------------------------
#
#   printDefaultConfig():  function for printing a configuration file template
#
#--------------------------------------------------------------------------------
def printDefaultConfig( cfgPars ):
    cfgReader = ConfigReader( cfgPars )
    if not cfgReader.isValid():
        print( "Errors while initialising config reader:", file=sys.stderr )
        for err in cfgReader.getErrors():
            print( "  --> %s" % err, file=sys.stderr )
        return None
    cfgReader.printCfg( useDefaults=True )


