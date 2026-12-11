#include "../DirectoryNode.h"
#include "../RadialLayout.h"
#include <cassert>

int main()
{
    DirectoryNode root;
    root.SetSize(10000);
    auto* a = root.AddChild();
    a->SetSize(5000);
    auto* leaf = a->AddChild();
    leaf->SetSize(5000);
    auto* b = root.AddChild();
    b->SetSize(4999);
    auto* tiny = root.AddChild();
    tiny->SetSize(1);
    RadialLayout chart, preview;
    chart.Build(root);
    preview.Build(*a);
    const auto index = chart.IndexOf(*leaf);
    assert(index < chart.Sectors().size());
    const auto& outer = chart.Sectors()[index];
    assert(outer.branch == a && outer.depth == 2);
    assert(chart.HitTest(outer.outerRadius, 90)->node == leaf);
    assert(chart.HitTest(outer.outerRadius, 270) == nullptr);
    assert(chart.HitTest(0, 0)->depth == 0 && chart.HitTest(0, 0)->node == &root);
    assert(chart.IndexOf(*tiny) == chart.Sectors().size());
    assert(preview.HitTest(0, 0)->node == a && preview.IndexOf(root) == preview.Sectors().size());
    assert(preview.Sectors()[preview.IndexOf(*leaf)].depth == 1);
}
