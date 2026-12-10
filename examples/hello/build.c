#define COIB_IMPLEMENTATION
#include "../../coib.h"
int main(int argc, char** argv) {
  COIB_INIT(argc, argv);

  // OPT1 using abstraction, keep things tidy

  relation {
    // array of input artefect, stored as ids
    in_art  = []
    // array of output artefect, stored as ids
    out_art = []
    // tells which output depends on which inputs for this relation
    // either as pair of ids to lookup or something that avoid repeating when 1 to many relation
    // like instead of  a-->b a-->c have a-->b,c 
    art_mapping = [ {.a, .b}, ... ] 
    //cmds are to be executed depending on their conditions
    //each cmds has a list (of ids) of in/out mapping to check
    //each cmds has 1 condition (id from preset array of conditions)
    //each condition have a kind that tells what to compare, only mtimes for now, lets me add some in the futre
    //amount is the number of condition satisfaction required
    //amount can be NONE, AT LEAST N, ALL
    //sat is a boolean gives you if the condition is satisfied by returning true or false
    //for now I dont see a need to add a func pointer to the actual condition code, a simple switch on kind and call a fixed func should be enough
    cmds = [{.maping_ids=[], .condition={.kind, .amount, .sat}}]
  }

  relation_begin()
  relation_set_in_art(...) or relation_add_in_art() //set at once or callable n times
  relation_set_out_art(...)
  relation_set_set_mapping(...) or USE_DEFAULT_EVENT_MAPPING() loops inputs by index 0 to n map to output using their order, is more in than out all exceess in are mapped to the last element, if more out same thing.
  relation_add_cmd(...)
  relation_add_cmd(...)
  relation_add_cmd(...)
  relation_end()
  //questioning the necessity of begin / end here ? maybe to serialize it for faster load on next run ? nonetheless the inside function are relevent

 CHECK_RELATIONS(relations) 

//OPT2 Raw commands, user handle things
// all commands are sync 
  
//user handle return code
 CMD_RUN("user command");
 if(CMD_RUN("user", "command", "1", "param", "per","arg"); /*variadic*/ == 0){...}

//user manage pretty much everything
if(get_mtime(user_input) > get_mtime(user_output)) CMD_RUN("user command");

}
