#include "../SnapshotStore.h"
#include <cassert>
#include <filesystem>
#include <fstream>

int wmain(int argc, wchar_t** argv)
{
    assert(argc==2);
    const std::filesystem::path dir(argv[1]);
    assert(std::filesystem::create_directory(dir));
    SnapshotStore store(dir.wstring());
    std::atomic_bool canceled{false};
    DirectoryNode root;
    root.SetName(L"D:\\");
    auto* branch=root.AddChild();
    branch->SetName(L"\u65e5");
    branch->SetSize(1LL<<34);
    root.SetSize(branch->Size());
    const auto rows=SnapshotStore::Flatten(root);
    const auto old=store.BeginScan(), fresh=store.BeginScan();
    assert(fresh>old && old>0);
    assert(store.Save(L"vol",fresh,100,rows));
    assert(!store.Save(L"vol",old,200,rows));
    auto hit=store.Load(L"vol\\\u65e5",L"D:\\\u65e5",canceled);
    assert(hit.root && hit.root->Size()==(1LL<<34) && hit.captureTime==100);
    assert(!store.Load(L"volume",L"",canceled).root);
    store.Touch(hit.token);
    auto next=store.BeginScan();
    auto empty=std::vector<SnapshotRow>{{-1,0,L"root",0}};
    assert(store.Save(L"vol\\\u65e5",next,300,empty));
    assert(store.Load(L"vol\\\u65e5",L"path",canceled).root->Size()==0);
    assert(store.Save(L"vol",store.BeginScan(),400,empty));
    assert(!store.Load(L"vol\\\u65e5",L"path",canceled).root);
    canceled=true;
    assert(!store.Load(L"vol",L"path",canceled).root);
    canceled=false;
    const auto db=dir/L"snapshots-v1.sqlite";
    std::filesystem::remove(db);
    SnapshotStore limited(dir.wstring(),128*1024,0);
    std::vector<SnapshotRow> batch=empty;
    for(int i=1;i<=360;++i) batch.push_back({0,i,L"child"+std::to_wstring(i),10});
    batch[0].last=360;
    auto first=limited.BeginScan();
    assert(limited.Save(L"a",first,1,batch));
    assert(limited.Save(L"b",limited.BeginScan(),2,batch));
    limited.Touch(first);
    assert(limited.Save(L"c",limited.BeginScan(),3,batch));
    assert(limited.Load(L"a",L"a",canceled).root && !limited.Load(L"b",L"b",canceled).root);
    std::ofstream(db,std::ios::trunc) << "corrupt";
    assert(limited.BeginScan()==0 && !limited.Load(L"a",L"a",canceled).root);
    std::filesystem::remove(db);
    std::filesystem::remove(dir);
}
