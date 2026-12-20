#include "resource_releaser.h"
#include <algorithm>
namespace ds::recovery {
bool releaseForTermination(ResourceSnapshot& s,std::size_t i,std::vector<int>& released){if(i>=s.allocation.size())return false;released.assign(s.resourceIds.size(),0);for(std::size_t j=0;j<s.resourceIds.size();++j){released[j]=s.allocation[i][j];s.available[j]+=released[j];s.allocation[i][j]=0;s.request[i][j]=0;s.need[i][j]=s.maximum[i][j];}return true;}
bool preemptEligibleResources(ResourceSnapshot& s,std::size_t i,const std::vector<ResourceInfo>& resources,std::vector<int>& released,std::vector<int>& blocked){if(i>=s.allocation.size())return false;released.assign(s.resourceIds.size(),0);blocked.assign(s.resourceIds.size(),0);for(std::size_t j=0;j<s.resourceIds.size();++j){auto it=std::find_if(resources.begin(),resources.end(),[&](const auto&r){return r.id==s.resourceIds[j];});const bool eligible=it!=resources.end()&&it->preemptible;if(eligible){released[j]=s.allocation[i][j];s.available[j]+=released[j];s.allocation[i][j]=0;s.need[i][j]=s.maximum[i][j];}else blocked[j]=s.allocation[i][j];}return true;}
}
