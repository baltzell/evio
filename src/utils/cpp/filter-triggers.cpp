#include <string>
#include <iostream>
#include "eviocc.h"
using namespace evio;

static std::vector<std::string> INFILENAMES;
static std::string OUTFILENAME = "";
static int TRIGGERMASK = 0;
static std::string USAGE = "\nUsage:  filter-triggers -oOutputfile -mmask file1.evio [file2.evio [...]]\n";

void Process(unsigned int &NEvents, unsigned int &NEvents_read)
{
    std::cout<<TRIGGERMASK<<std::endl;
    std::cout<<OUTFILENAME<<std::endl;
    const uint32_t maxRecordBytes     = 1000000;
    const uint32_t maxEventsPerRecord = 1000;
    const size_t   bufferBytes        = 1000000;

    std::unique_ptr<EventWriter> writer = std::make_unique<EventWriter>(
        OUTFILENAME,
        "", "", 1, 0,
        maxRecordBytes, maxEventsPerRecord,
        ByteOrder::ENDIAN_LOCAL,
        "",
        true, false,
        nullptr, 1, 0, 1, 1,
        Compressor::UNCOMPRESSED, 1, 0,
        bufferBytes
    );

    const int crate_trig2 = 38;
    const int bank_ti = 57610;
    //const int bank_hd = 57651;

    for (auto filename : INFILENAMES) {
        try {
            EvioReader reader(filename);
            std::shared_ptr<EvioEvent> event;
            while ((event = reader.parseNextEvent())) {
                bool keeper = false;
                std::vector< std::shared_ptr< BaseStructure > > & crates = event->getChildren();
                for (unsigned int i=0; i<crates.size(); i++) {
                    int crate_tag = crates[i]->getHeader()->getTag();
                    std::vector< std::shared_ptr< BaseStructure > > & banks = crates[i]->getChildren();
                    if (crate_tag != crate_trig2) {
                        for (unsigned int j=0; j<banks.size(); j++) {
                            int bank_tag = banks[j]->getHeader()->getTag();
                            if (bank_tag == bank_ti) { 
                                std::vector<uint32_t> idata = banks[j]->getUIntData();
                                long timestamp = idata[2];
                                if (timestamp & TRIGGERMASK) {
                                    keeper = true;
                                    break;
                                }
                                //std::cout<<timestamp<<" ";
                                //for (unsigned int k=0; k<idata.size(); k++) {
                                //    std::cout<<idata[k]<<" ";
                                //}
                                //std::cout<<std::endl;
                            }
                        }
                    }
                }
                NEvents_read++;
                if (keeper) {
                    writer->writeEvent(event);
                    NEvents++;
                }
            }
        } catch (const std::exception &e) {
            std::cerr << "Error processing file " << filename << ": " << e.what() << std::endl;
            continue;
        }
    }

    writer->close();
    std::cout << "Done. " << NEvents_read << " events read, " << NEvents << " written." << std::endl;
}

void ParseCommandLineArguments(int argc, char* argv[]) {
    INFILENAMES.clear();
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        std::string val = arg.substr(2, arg.size());
        if (arg[0] == '-') {
            switch (arg[1]) {
                case 'h': std::cout<<USAGE<<std::endl; exit(0);
                case 'o': OUTFILENAME = val; break;
                case 'm': {
                    if (val.starts_with("0x")) TRIGGERMASK = std::stoi(val.substr(2,arg.size()),0,16);
                    else TRIGGERMASK = std::stoi(val);
                    break;
                }
                default:
                    std::cerr << USAGE << std::endl;
                    std::cerr << "Unknown option: " << arg << std::endl;
                    exit(1);
            }
        } else INFILENAMES.push_back(arg);
    }
    if (INFILENAMES.empty()) {
        std::cerr<<USAGE<<"\nERROR!  You must specify at least one input file!\n"<<std::endl;
        exit(1);
    }
    if (OUTFILENAME.size() == 0) {
        std::cerr<<USAGE<<"\nERROR!  You must specify an output file with -o!\n"<<std::endl;
        exit(1);
    }
    if (TRIGGERMASK <= 0) {
        std::cerr<<USAGE<<"\nERROR!  You must specify a positive trigger mask with -m!\n"<<std::endl;
        exit(1);
    }
}

int main(int argc, char* argv[]) {
    ParseCommandLineArguments(argc, argv);
    unsigned int NEvents = 0;
    unsigned int NEvents_read = 0;
    Process(NEvents, NEvents_read);
    std::cout<<"Events read/write:  "<<NEvents_read<<"/"<<NEvents<<std::endl;
    return 0;
}

