#include <string>
#include <iostream>

#include "eviocc.h"

using namespace evio;

static std::vector<char*> INFILENAMES;
static char* OUTFILENAME = nullptr;

void Usage() {
    std::cout << "\nUsage:\n";
    std::cout << "  evio_merge_files [-oOutputfile] file1.evio file2.evio ...\n\n";
    std::cout << "Options:\n";
    std::cout << "  -oOutputfile   Set output filename (default: merged.evio)\n";
    std::cout << "\nThis tool merges multiple EVIO files into one output file.\n";
    exit(0);
}

void ParseCommandLineArguments(int argc, char* argv[]) {
    INFILENAMES.clear();

    for (int i = 1; i < argc; ++i) {
        char* ptr = argv[i];
        if (ptr[0] == '-') {
            switch (ptr[1]) {
                case 'h': Usage(); break;
                case 'o': OUTFILENAME = &ptr[2]; break;
                default:
                    std::cerr << "Unknown option: " << ptr << std::endl;
                    Usage();
            }
        } else {
            INFILENAMES.push_back(ptr);
        }
    }

    if (INFILENAMES.empty()) {
        std::cerr << "\nYou must specify at least one input file!\n" << std::endl;
        Usage();
    }

    if (!OUTFILENAME) {
        OUTFILENAME = new char[256];
        strcpy(OUTFILENAME, "merged.evio");
    }
}

void Process(unsigned int &NEvents, unsigned int &NEvents_read)
{
    const uint32_t maxRecordBytes     = 1000000;
    const uint32_t maxEventsPerRecord = 1000;
    const size_t   bufferBytes        = 1000000;
    std::string outFile(OUTFILENAME);

    std::unique_ptr<EventWriter> writer = std::make_unique<EventWriter>(
        outFile,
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
    const int bank_hd = 57651;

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
                                //std::cout<<timestamp<<" ";
                                //for (unsigned int k=0; k<idata.size(); k++) {
                                //    std::cout<<idata[k]<<" ";
                                //}
                                //std::cout<<std::endl;
                                if (timestamp%5 == 0) keeper = true;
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

int main(int argc, char* argv[]) {
    ParseCommandLineArguments(argc, argv);
    unsigned int NEvents = 0;
    unsigned int NEvents_read = 0;
    Process(NEvents, NEvents_read);
    std::cout<<"Events read/write:  "<<NEvents_read<<"/"<<NEvents<<std::endl;
    return 0;
}

