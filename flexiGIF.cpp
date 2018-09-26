// //////////////////////////////////////////////////////////
// flexigif.cpp
// Copyright (c) 2018 Stephan Brumme. All rights reserved.
// see https://create.stephan-brumme.com/flexigif-lossless-gif-lzw-optimization/

#include "GifImage.h"
#include "LzwEncoder.h"

#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <ctime>

namespace
{
  // ----- constants -----
  /// program version
  const auto Version = "2018.09b";
  /// return codes
  enum ReturnCode
  {
    NoError                 = 0,
    GenericException        = 1,
    ParameterOutOfRange     = 2,
    MoreThanTwoFilenames    = 3,
    MissingParameter        = 4,
    ContradictingParameters = 5,
    SameFile                = 6,
    DontOverwrite           = 7,
    NotImplemented          = 8,
    NoFrameFound            = 9
  };
}


// terminate program, show help
void help(const std::string& errorMsg = "", int errorCode = NoError, bool showHelp = true)
{
  // error
  if (!errorMsg.empty())
    std::cout << "ERROR: " << errorMsg << std::endl
              << std::endl;

  // default help
  std::cout << "flexiGIF " << Version << ", written by Stephan Brumme" << std::endl
            << "Usage: flexigif [options] INPUTFILE OUTPUTFILE" << std::endl
            << std::endl
            << "Options:" << std::endl
            << " -p   --prettygood         same as '-a=1 -n -m=1 -d=4096' => typically the best results" << std::endl
            << " -a=x --alignment=x        blocks starts at multiples of x (default is -a=1 => best compression but may be slow)" << std::endl
            << " -d=x --dictionary=x       maximum size of the LZW dictionary (default is -d=4096)" << std::endl
            << " -t=x --maxtokens=x        maximum number of tokens per block (default is -t=20000)" << std::endl
            << " -c   --compatible         create files that should be more compatible to faulty decoders" << std::endl
            << " -l   --deinterlace        ensure that output is not interlaced" << std::endl
            << " -g   --greedy             enable     greedy match search (default)" << std::endl
            << " -n   --nongreedy          enable non-greedy match search (much slower but slightly better compression)" << std::endl
            << " -m=x --minimprovement=x   minimum number of bytes saved by a non-greedy match (requires parameter -n)" << std::endl
            << " -i   --info               analyze internal structure of INPUTFILE" << std::endl
            << " -f   --force              overwrite OUTPUTFILE if it already exists" << std::endl
            << " -r   --splitruns          allow partial matching of long runs of the same byte (requires parameter -n)" << std::endl
            << " -s   --summary            when finished, compare filesize of INPUTFILE and OUTPUTFILE" << std::endl
            << " -v   --verbose            show debug messages" << std::endl
            << " -q   --quiet              no output during compression" << std::endl
            //<< " -b=x  --benchmark=x       benchmark GIF decoder, x stands for the number of iterations (default: x=100)" << std::endl
            //<< "      --ppm=x              store x-th frame in PPM format in OUTPUTFILE" << std::endl
            << " -h   --help               display this help screen" << std::endl
            << std::endl
            << "See https://create.stephan-brumme.com/flexigif-lossless-gif-lzw-optimization/ for more infos" << std::endl;

  exit(errorCode);
}


// let's go !
int main(int argc, char** argv)
{
  // no parameters at all
  if (argc == 1)
    help();

  // filenames
  std::string input;
  std::string output;

  // other parameters
  bool inputInfo   = false;
  bool showSummary = false;
  bool overwrite   = false;
  bool quiet       = false;
  bool verbose     = false;
  bool deinterlace = false;
  bool benchmark   = false;
  unsigned int iterations = 10; // benchmark only: repeat x times
  bool saveAsPpm   = false;
  unsigned int ppmFrame = 0;    // only relevant if saveAsPpm is true

  // optimizer
  unsigned int alignment = 1;
  LzwEncoder::OptimizationSettings optimize;
  optimize.verbose   = false;
  optimize.nongreedy = 0;
  optimize.minImprovement = 1;
  optimize.splitRuns = false;
  optimize.maxDictionary = LzwEncoder::MaxDictionary + 1; // plus 1 => allow full dictionary
  //optimize.minTokens = 1; // TODO: avoid extremely short blocks ... looks like there is a cost estimation bug somewhere
  optimize.maxTokens = 20000;
  optimize.startWithClearCode = false;

  // parse parameters
  for (int i = 1; i < argc; i++)
  {
    std::string current = argv[i];

    // no option => must be a filename
    if (current[0] != '-')
    {
      // first comes the input file
      if (input.empty())
      {
        input = current;
        continue;
      }
      // then the output file
      if (output.empty())
      {
        output = current;
        continue;
      }

      // but at most two filenames ...
      help("more than two filenames specified", MoreThanTwoFilenames);
    }

    // help
    if (current == "-h" || current == "--help")
      help();

    // info
    if (current == "-i" || current == "--info")
    {
      inputInfo = true;
      continue;
    }

    // summary
    if (current == "-s" || current == "--summary")
    {
      if (quiet)
        help("flag -s (show summary) contradicts -q (quiet)", ContradictingParameters);
      showSummary = true;
      continue;
    }

    // overwrite
    if (current == "-f" || current == "--force")
    {
      overwrite = true;
      continue;
    }

    // verbose
    if (current == "-v" || current == "--verbose")
    {
      if (quiet)
        help("flag -v (verbose) contradicts -q (quiet)", 2);

      verbose           = true;
      optimize.verbose  = true;
      GifImage::verbose = true;
      continue;
    }

    // quiet
    if (current == "-q" || current == "--quiet")
    {
      if (verbose)
        help("flag -q (quiet) contradicts -v (verbose)",      ContradictingParameters);
      if (showSummary)
        help("flag -q (quiet) contradicts -s (show summary)", ContradictingParameters);

      quiet = true;
      continue;
    }

    // non-greedy
    if (current == "-n" || current == "--nongreedy")
    {
      optimize.nongreedy = 1;
      continue;
    }

    // greedy
    if (current == "-g" || current == "--greedy")
    {
      optimize.nongreedy = 0;
      continue;
    }

    // split runs
    if (current == "-r" || current == "--splitruns")
    {
      optimize.splitRuns = true;
      continue;
    }

    // deinterlace
    if (current == "-l" || current == "--deinterlace")
    {
      deinterlace = true;
      continue;
    }

    // good settings
    if (current == "-p" || current == "--prettygood")
    {
      alignment = 1;
      optimize.nongreedy = 1;
      optimize.minImprovement =     1;
      optimize.maxDictionary  =  4096;
      optimize.maxTokens      = 20000;
      continue;
    }

    // enhance compatibility
    if (current == "-c" || current == "--compatible")
    {
      optimize.maxDictionary  = 4095;
      optimize.nongreedy      =    0;
      optimize.startWithClearCode = true;
      continue;
    }

    // adjustable parameters
    bool hasValue = false;
    int  value = 0;
    size_t splitAt = current.find('=');
    if (splitAt != std::string::npos)
    {
      // get right-hand side and store number in variable name "value"
      value = atoi(current.substr(splitAt + 1).c_str());
      // keep only left-hand side of parameter
      current.resize(splitAt);
      hasValue = true;
    }

    // alignment/blockstart
    if (current == "-a" || current == "--alignment")
    {
      if (value <= 0)
        help("parameter -a/--alignment cannot be zero", ParameterOutOfRange, false);

      alignment = (unsigned int)value;
      continue;
    }

    // maximum size of dictionary
    if (current == "-d" || current == "--dictionary")
    {
      if (value <= 0)
        help("parameter -d/--dictionary cannot be zero", ParameterOutOfRange, false);

      optimize.maxDictionary = (unsigned int)value;
      continue;
    }

    // maximum number of tokens per block
    if (current == "-t" || current == "--maxtokens")
    {
      if (value < 0)
        value = 0; // no limit

      optimize.maxTokens = (unsigned int)value;
      continue;
    }

    // non-greedy minimum improvement
    if (current == "-m" || current == "--minimprovement")
    {
      if (value <= 0)
        help("parameter -m/--minimprovement cannot be zero", ParameterOutOfRange, false);

      optimize.minImprovement = (unsigned int)value;
      continue;
    }

    // benchmark, user-defined number of iterations
    if (current == "-b" || current == "--benchmark")
    {
      benchmark  = true;
      iterations = hasValue ? value : 100; // default: decode 100x
      if (value < 1)
        help("parameter -b/--benchmark cannot be zero", ParameterOutOfRange, false);
      continue;
    }

    // PPM output
    if (current == "--ppm")
    {
      saveAsPpm = true;
      ppmFrame  = hasValue ? value : 1; // first frame by default
      continue;
    }

    // whoopsie ...
    help("unknown parameter " + current, 1);
  }

  try
  {
    // check parameter combinations
    if (optimize.nongreedy == 0 && optimize.splitRuns)
      help("parameter -r requires -n", MissingParameter);

    // only one parameter: a file name => automatically switch to "info mode"
    if (argc == 2 && !input.empty())
      inputInfo = true;

    // show GIF/LZW infos about input file
    if (inputInfo)
    {
      if ( input .empty())
        help("no filename provided", MissingParameter, false);
      if (!output.empty())
        help("too many filenames provided (accepting only one)", MoreThanTwoFilenames, false);

      // just load and parse
      GifImage::verbose = true;
      GifImage info(input);
      return NoError;
    }

    // benchmark
    if (benchmark)
    {
      if (input.empty())
        help("missing INPUTFILE", MissingParameter, false);

      std::cout << "benchmarking '" << input << "' ..." << std::endl
                << "decoding GIF, " << iterations << " iterations" << std::endl;

      auto start = clock();

      unsigned int numDecodedFrames = 0;
      unsigned long long numPixels  = 0;

      for (unsigned int i = 0; i < iterations; i++)
      {
        // parse file
        GifImage gif(input);

        // error during decoding
        if (gif.getNumFrames() == 0)
          help("no frames found in " + input, NoFrameFound, false);

        // statistics
        numDecodedFrames += gif.getNumFrames();
        for (unsigned int frame = 0; frame < gif.getNumFrames(); frame++)
          numPixels += gif.getFrame(frame).pixels.size();

        // disable verbose output for the 2..n frames
        GifImage::verbose = false;
      }

      auto finish = clock();
      auto seconds  = (finish - start) / float(CLOCKS_PER_SEC);
      auto perFile  = seconds / iterations;
      auto perFrame = seconds / numDecodedFrames;
      auto throughput = numPixels / seconds;
      std::cout   << std::fixed
                  << "elapsed:    " << std::setw(8) << std::setprecision(6) << seconds  << " seconds" << std::endl
                  << "per file:   " << std::setw(8) << std::setprecision(6) << perFile  << " seconds" << std::endl;
      if (iterations != numDecodedFrames)
        std::cout << "per frame:  " << std::setw(8) << std::setprecision(6) << perFrame << " seconds" << std::endl;
      std::cout   << "throughput: " << std::setw(8) << std::setprecision(3) << throughput / 1000000 << " megapixel/second" << std::endl;
      return NoError;
    }

    if (input .empty())
      help("missing INPUTFILE",  MissingParameter);
    if (output.empty())
      help("missing OUTPUTFILE", MissingParameter);

    // same name ?
    if (input == output)
      help("INPUTFILE and OUTPUTFILE cannot be the same filename", SameFile, false);

    // don't overwrite by default
    if (!overwrite)
    {
      std::fstream checkOutput(output.c_str());
      if (checkOutput)
        help("OUTPUTFILE already exists, please use -f to overwrite an existing file", DontOverwrite, false);
    }

    // store a single frame in PPM format
    if (saveAsPpm)
    {
      GifImage gif(input);

      // use 0-index internally instead of 1-index
      ppmFrame--;
      if (ppmFrame >= gif.getNumFrames()) // note: if ppmFrame was 0 => -1 => 0xFFFFFF... => a very large number
        help("please specify a valid frame name.", ParameterOutOfRange);

      gif.dumpPpm(output, ppmFrame);

      return NoError;
    }

    // -------------------- process input --------------------

    auto start = clock();

    if (!quiet)
      std::cout << "flexiGIF " << Version << ", written by Stephan Brumme" << std::endl;
    if (verbose)
    {
      std::cout << "used options: -a=" << alignment
                <<              " -d=" << optimize.maxDictionary
                <<              " -t=" << optimize.maxTokens;
      if (optimize.startWithClearCode)
        std::cout << " -c";
      if (overwrite)
        std::cout << " -f";
      if (optimize.nongreedy != 0)
        std::cout << " -n";
      if (quiet)
        std::cout << " -q";
      if (optimize.nongreedy != 0 && optimize.splitRuns)
        std::cout << " -r";
      if (showSummary)
        std::cout << " -s";
      if (verbose)
        std::cout << " -v";
      std::cout << std::endl;
    }

    // load GIF
    GifImage gif(input);

    // error during decoding ?
    if (gif.getNumFrames() == 0)
      help("no frames found in " + input, NoFrameFound, false);

    // determine minCodeSize, often 8 (up to 256 colors)
    optimize.minCodeSize = 1;
    // look for largest byte in each frame
    unsigned char maxValue = 0;
    const unsigned char EightBits = 0x80;
    for (unsigned int frame = 0; frame < gif.getNumFrames() && maxValue < EightBits; frame++)
    {
      // get bytes / pixels
      const auto& indices = gif.getFrame(frame).pixels;
      for (size_t i = 0; i < indices.size(); i++)
        // larger ?
        if (maxValue < indices[i])
        {
          maxValue = indices[i];
          // at least 8 bits ? => maximum
          if (maxValue >= EightBits)
            break;
        }
    }
    // compute number of bits
    while (maxValue >= (1 << optimize.minCodeSize))
      optimize.minCodeSize++;
    // codeSize = 1 is not allowed by spec, even b/w images have codeSize = 2
    if (optimize.minCodeSize == 1)
      optimize.minCodeSize = 2;

    // de-interlace non-animated GIFs
    if (deinterlace)
    {
      if (gif.getNumFrames() > 1)
        help("de-interlacing is not supported yet for animated GIFs", NotImplemented, false);
      gif.setInterlacing(false);
    }

    // -------------------- generate output --------------------

    // optimize all frames
    auto numFrames = gif.getNumFrames();
    std::vector<std::vector<bool> > optimizedFrames;
    for (unsigned int frame = 0; frame < numFrames; frame++)
    {
      // get LZW bytes
      const GifImage::Frame& current = gif.getFrame(frame);
      const std::vector<unsigned char>& indices = current.pixels;
      LzwEncoder encoded(indices);
      optimize.minCodeSize = current.codeSize;

      unsigned int percentageDone = 0;
      int pos = (int)indices.size() - 1;
      for (int i = pos; i >= 0; i--)
      {
        // only if block starts at multiple of blocksize
        if (i % alignment != 0)
          continue;

        // show progress
        auto percentage = 100 - (100 * i / indices.size());
        if (percentage != percentageDone && !quiet)
        {
          std::cout << "    \rframe " << frame+1 << "/" << numFrames << " (" << indices.size() << " pixels): "
                    << percentage << "% done" << std::flush;
          percentageDone = (unsigned int)percentage;
        }

        // estimate cost
        encoded.optimizePartial(i, 0, false, true, optimize);
      }

      if (!quiet)
        std::cout << std::endl;

      auto optimized = encoded.optimize(optimize);
      optimizedFrames.push_back(optimized);
    }

    // write to disk
    gif.writeOptimized(output, optimizedFrames, optimize.minCodeSize);

    // measure duration
    auto finish = clock();
    auto seconds = (finish - start) / float(CLOCKS_PER_SEC);

    // bonus output :-)
    if (showSummary)
    {
      // get filesizes
      std::fstream in (input .c_str(), std::ios::in | std::ios::binary);
      std::fstream out(output.c_str(), std::ios::in | std::ios::binary);
      in .seekg(0, in .end);
      out.seekg(0, out.end);
      int before = (int)in .tellg();
      int now    = (int)out.tellg();

      // smaller, larger ?
      int diff   = before - now;
      if (diff == 0)
        std::cout << "no optimization found for '" << input << "'" << std::endl;
      if (diff >  0)
        std::cout << "'" << output << "' is " <<  diff << " bytes smaller than '" << input << "' (" << now << " vs " << before << " bytes) => "
                  << "you saved " << std::fixed << std::setprecision(3) << (diff * 100.0f / before) << "%."
                  << " Finished after " << std::setprecision(2) << seconds << " seconds." << std::endl;
      if (diff <  0)
      {
        std::cout << "'" << output << "' is " << -diff << " bytes larger than '" << input << "' (" << now << " vs " << before << " bytes).";
        if (alignment > 1 || optimize.nongreedy == 0)
          std::cout << " Please use more aggressive optimization settings.";
        std::cout << " Finished after " << std::fixed << std::setprecision(2) << seconds << " seconds." << std::endl;
      }
    }
  }
  catch (const char* e)
  {
    std::cerr << "ERROR: " << (e ? e : "(no message)") << std::endl;
    return GenericException;
  }
  catch (std::exception& e)
  {
    std::cerr << "ERROR: " << (e.what() ? e.what() : "(no message)") << std::endl;
    return GenericException;
  }
  catch (...)
  {
    std::cerr << "ERROR: unknown exception caught" << std::endl;
    return GenericException;
  }

  return NoError;
}
