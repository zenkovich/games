#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "o2/Utils/Math/Math.h"

#include <algorithm>
#include <cmath>

void CastleArchitect::PlaceAt(Built& built, float centerX, float frontY, float rise)
{
    Move(built, Vec3F(centerX - (built.zoneMin.x + built.zoneMax.x)*0.5f, frontY - built.min.y, rise));
}

void CastleArchitect::BuildSite(int seed, Vector<StagePlan>& plans)
{
    const float lineGap = 15.0f; // Between the lines of the site
    const float yardGap = 12.0f; // Added before the main building: it stands at the back of a yard
    const float houseGap = 9.0f; // Between the buildings of a row
    const float joint = 0.05f;   // Between the structures standing side by side
    const float inset = 2.0f;    // Between the side walls and what stands along them
    const float ringGap = 3.0f;  // Between the walls round the main building and what stands in their ring
    const float maxLine = 33.0f; // The outer line with its towers is never wider: the view of its stage is narrow
    const float minRoad = 4.0f;
    const float climbGap = 1.6f; // Room for the slope up to a line standing higher than the one before, per unit
    const float climbMin = 12.0f;
    float road = 6.0f;           // Half width of the road from the gate to the main building

    int count = plans.Count();
    Vector<Built> built;
    built.Resize(count);
    std::vector<int> roles[rolesCount];
    for (int i = 0; i < count; i++)
        roles[(int)plans[i].role].push_back(i);

    // The second of a pair standing mirrored to the first is its twin when their plans are the same
    auto samePlan = [&](const StagePlan& a, const StagePlan& b)
    {
        return a.layout == b.layout && a.width == b.width && a.wall == b.wall && a.roof == b.roof &&
            a.height == b.height && a.archetype == b.archetype && a.floors == b.floors && a.rise == b.rise &&
            a.shape == b.shape && a.count == b.count && a.word == b.word;
    };

    auto build = [&](int i)
    {
        int twin = -1;
        const std::vector<int>& same = roles[(int)plans[i].role];
        int at = (int)(std::find(same.begin(), same.end(), i) - same.begin());
        bool paired = plans[i].role != Role::Gate && plans[i].role != Role::Main && plans[i].role != Role::Inner &&
            plans[i].role != Role::Free;
        if (paired && at%2 == 1 && samePlan(plans[same[at - 1]], plans[i]))
            twin = same[at - 1];

        built[i] = BuildPart(seed, i, plans[i], twin);
        if (plans[i].role == Role::Aside)
            Turn(built[i], at%2 == 0 ? 1 : 3);
    };

    for (int i = 0; i < count; i++)
    {
        Role role = plans[i].role;
        if (role != Role::Enclosure && role != Role::InnerEnclosure && role != Role::Outer && role != Role::Gate &&
            role != Role::Inner)
            build(i);
    }

    // The inner line reaches out to its towers, as wide as the ring round the main building has to be
    float ringNeed = 0.0f;
    for (int i : roles[(int)Role::Main])
        ringNeed = Math::Max(ringNeed, built[i].Width()*0.5f + ringGap + 0.5f);

    float innerFlankWidth = roles[(int)Role::InnerFlank].size() >= 2 ?
        built[roles[(int)Role::InnerFlank][0]].Width() : 0.0f;
    for (int i : roles[(int)Role::Inner])
    {
        int want = (int)std::ceil((ringNeed - innerFlankWidth*0.5f)*2.0f/(float)roles[(int)Role::Inner].size());
        if (!roles[(int)Role::InnerEnclosure].empty())
            plans[i].width = Math::Max(plans[i].width, want);

        build(i);
    }

    // How wide the yard has to be: half of it from the road
    float need = 6.0f;
    const std::vector<int>& rows = roles[(int)Role::Row];
    for (int k = 0; k + 1 < (int)rows.size(); k += 2)
        need = Math::Max(need, minRoad + Math::Max(built[rows[k]].Width(), built[rows[k + 1]].Width()) + inset);

    const std::vector<int>& watches = roles[(int)Role::Watch];
    if (!watches.empty())
        need = Math::Max(need, built[watches[0]].Width() + 3.0f + inset);

    float asideWidth = 0.0f;
    for (int i : roles[(int)Role::Aside])
        asideWidth = Math::Max(asideWidth, built[i].Width());

    if (asideWidth > 0.0f)
        need = Math::Max(need, asideWidth + inset + 3.0f);

    float innerHalf = 0.0f;
    for (int i : roles[(int)Role::Inner])
        innerHalf += built[i].Width()*0.5f;

    for (int i : roles[(int)Role::InnerFlank])
        innerHalf += built[i].Width()*0.5f + joint;

    need = Math::Max(need, innerHalf + inset);
    for (int i : roles[(int)Role::Main])
        need = Math::Max(need, built[i].Width()*0.5f + inset);

    // The outer line reaches out to the towers of its ends; the side walls stand along their middles
    float flankWidth = 0.0f;
    const std::vector<int>& flankList = roles[(int)Role::Flank];
    if (flankList.size() >= 2)
        flankWidth = built[flankList[0]].Width();

    const std::vector<int>& outerList = roles[(int)Role::Outer];
    const std::vector<int>& gateList = roles[(int)Role::Gate];
    float lineHalf = need + 0.5f - flankWidth*0.5f;
    lineHalf = Math::Min(lineHalf, maxLine*0.5f - flankWidth);
    if (!gateList.empty())
    {
        int gate = gateList[0];
        StagePlan plan = plans[gate];
        if (outerList.empty())
            plan.width = Math::Max(plan.width, (int)std::ceil(lineHalf*2.0f));

        plans[gate] = plan;
        build(gate);

        float rest = Math::Max(0.0f, lineHalf - built[gate].Width()*0.5f);
        for (int i : outerList)
        {
            plans[i].width = Math::Max(plans[i].width, (int)std::ceil(rest));
            build(i);
        }
    }
    else
    {
        for (int i : outerList)
        {
            int want = (int)std::ceil(lineHalf*2.0f/(float)outerList.size());
            if (plans[i].span <= 0)
                plans[i].width = Math::Max(plans[i].width, want);

            build(i);
        }
    }

    auto rise = [&](int i) { return plans[i].rise; };

    // A line standing higher than the ones before it steps back by the slope up to it
    float climbed = 0.0f;
    auto climb = [&](const std::vector<int>& list)
    {
        float top = climbed;
        for (int i : list)
            top = Math::Max(top, rise(i));

        // A raised ground takes its apron and a slope at least
        float extra = top > climbed + 0.5f ? Math::Max((top - climbed)*climbGap, climbMin) : 0.0f;
        climbed = top;
        return extra;
    };
    auto faceOffset = [&](int i) { return plans[i].layout == Layout::Fort ? 1.0f : 0.0f; };
    float siteBack = -1e9f;
    float siteFront = 1e9f;
    auto put = [&](int i, float centerX, float frontY)
    {
        PlaceAt(built[i], centerX, frontY, rise(i));
        siteBack = Math::Max(siteBack, built[i].max.y);
        siteFront = Math::Min(siteFront, built[i].min.y);
    };

    // The outer line: the gate in the middle, the walls on both sides of it; without a gate the walls side by side
    const std::vector<int>& outer = roles[(int)Role::Outer];
    const std::vector<int>& gates = roles[(int)Role::Gate];
    bool line = !outer.empty() || !gates.empty();
    float left = 0.0f, right = 0.0f;
    if (!gates.empty())
    {
        int gate = gates[0];
        put(gate, 0.0f, -faceOffset(gate));
        left = built[gate].zoneMin.x;
        right = built[gate].zoneMax.x;
        for (int k = 0; k < (int)outer.size(); k++)
        {
            int i = outer[k];
            float width = built[i].Width();
            if (k%2 == 0)
            {
                put(i, left - joint - width*0.5f, -faceOffset(i));
                left -= width + joint;
            }
            else
            {
                put(i, right + joint + width*0.5f, -faceOffset(i));
                right += width + joint;
            }
        }
    }
    else if (!outer.empty())
    {
        float total = 0.0f;
        for (int i : outer)
            total += built[i].Width() + joint;

        float x = -total*0.5f;
        for (int i : outer)
        {
            put(i, x + built[i].Width()*0.5f, -faceOffset(i));
            x += built[i].Width() + joint;
        }

        left = -total*0.5f;
        right = total*0.5f;
    }
    else
    {
        left = -road;
        right = road;
    }

    float innerLeft = left, innerRight = right;
    float lineBack = line ? siteBack : 0.0f;
    climb(outer);
    climb(gates);
    float lineRise = climbed;

    // Towers at the ends of the line, standing across it
    float lineMiddle = 0.6f;
    const std::vector<int>& flanks = roles[(int)Role::Flank];
    float flankBack = lineBack;
    for (int k = 0; k < (int)flanks.size(); k++)
    {
        int i = flanks[k];
        float width = built[i].Width();
        float front = line ? lineMiddle - built[i].Depth()*0.5f : 0.0f;
        if (k%2 == 0)
        {
            put(i, left - joint - width*0.5f, front);
            left -= width + joint;
        }
        else
        {
            put(i, right + joint + width*0.5f, front);
            right += width + joint;
        }

        flankBack = Math::Max(flankBack, built[i].max.y);
    }

    // The yard reaches to the side walls, which stand along the middles of the end towers, or at the ends of the line
    float sideHalf = flanks.size() >= 2 ? Math::Min(-(built[flanks[0]].zoneMin.x + built[flanks[0]].zoneMax.x)*0.5f,
                                                     (built[flanks[1]].zoneMin.x + built[flanks[1]].zoneMax.x)*0.5f) :
                                          Math::Min(-innerLeft, innerRight);
    float half = Math::Max(sideHalf - 0.5f, 6.0f);
    bool anyFront = line || !flanks.empty();
    float cursor = anyFront ? Math::Max(lineBack, flankBack) + lineGap : 0.0f;

    // Watchtowers inside the corners of the line, in pairs never closer than a gap; a lonely one in the right corner
    cursor += climb(watches);
    float watchBack = cursor - lineGap;
    for (int k = 0; k < (int)watches.size(); k++)
    {
        int i = watches[k];
        float width = built[i].Width();
        float front = cursor + (float)(k/2)*(built[i].Depth() + lineGap);
        bool leftSide = k%2 == 0 && k + 1 < (int)watches.size();

        float x = Math::Max(half - inset - width*0.5f, width*0.5f + 3.0f);
        put(i, leftSide ? -x : x, front);
        watchBack = Math::Max(watchBack, built[i].max.y);
    }

    if (!watches.empty())
        cursor = watchBack + lineGap;

    // Rows of buildings on both sides of the road, their fronts to the gate; the last odd one in the middle
    for (int k = 0; k + 1 < (int)rows.size(); k += 2)
    {
        float widest = Math::Max(built[rows[k]].Width(), built[rows[k + 1]].Width());
        road = Math::Clamp(half - inset - widest, 1.5f, road);
    }

    cursor += climb(rows);
    float rowFront = cursor, rowBack = cursor - lineGap;
    float usedLeft = road, usedRight = road;
    int pairs = (int)rows.size()/2*2;
    for (int k = 0; k < (int)rows.size(); k++)
    {
        int i = rows[k];
        float width = built[i].Width();
        if (k >= pairs)
        {
            float front = usedLeft > road || usedRight > road ? rowBack + lineGap : rowFront;
            put(i, 0.0f, front);
            rowBack = Math::Max(rowBack, built[i].max.y);
            break;
        }

        bool leftSide = k%2 == 0;
        float& used = leftSide ? usedLeft : usedRight;
        if (used > road && used + width > half - inset + 0.01f)
        {
            rowFront = rowBack + lineGap;
            usedLeft = usedRight = road;
        }

        put(i, leftSide ? -(used + width*0.5f) : used + width*0.5f, rowFront);
        used += width + houseGap;
        rowBack = Math::Max(rowBack, built[i].max.y);
    }

    if (!rows.empty())
        cursor = rowBack + lineGap;

    // Buildings along the inner sides, facing the yard
    const std::vector<int>& asides = roles[(int)Role::Aside];
    cursor += climb(asides);
    float bandFront = cursor, bandBack = cursor - lineGap;
    float sideLeft = bandFront, sideRight = bandFront;
    for (int k = 0; k < (int)asides.size(); k++)
    {
        int i = asides[k];
        bool leftSide = k%2 == 0;
        float width = built[i].Width();
        float& at = leftSide ? sideLeft : sideRight;
        put(i, leftSide ? -half + inset + width*0.5f : half - inset - width*0.5f, at);
        at = built[i].max.y + houseGap;
        bandBack = Math::Max(bandBack, built[i].max.y);
    }

    // The inner line before the main building, its towers at the ends
    float ringLeft = 0.0f, ringRight = 0.0f, ringStart = 0.0f;
    const std::vector<int>& inner = roles[(int)Role::Inner];
    const std::vector<int>& innerFlanks = roles[(int)Role::InnerFlank];
    if (!inner.empty() || !innerFlanks.empty())
    {
        if (!asides.empty())
            cursor = bandBack + lineGap;

        cursor += Math::Max(climb(inner), climb(innerFlanks));
        float total = 0.0f;
        for (int i : inner)
            total += built[i].Width() + joint;

        float x = -total*0.5f;
        float back = cursor;
        for (int i : inner)
        {
            put(i, x + built[i].Width()*0.5f, cursor - faceOffset(i));
            x += built[i].Width() + joint;
            back = Math::Max(back, built[i].max.y);
        }

        float innerL = inner.empty() ? -road : -total*0.5f;
        float innerR = inner.empty() ? road : total*0.5f;
        ringLeft = innerL;
        ringRight = innerR;
        ringStart = back;
        for (int k = 0; k < (int)innerFlanks.size(); k++)
        {
            int i = innerFlanks[k];
            float width = built[i].Width();
            float front = cursor + lineMiddle - built[i].Depth()*0.5f;
            if (k%2 == 0)
            {
                put(i, innerL - joint - width*0.5f, front);
                innerL -= width + joint;
            }
            else
            {
                put(i, innerR + joint + width*0.5f, front);
                innerR += width + joint;
            }

            back = Math::Max(back, built[i].max.y);
            if (k%2 == 0)
                ringLeft = (built[i].zoneMin.x + built[i].zoneMax.x)*0.5f;
            else
                ringRight = (built[i].zoneMin.x + built[i].zoneMax.x)*0.5f;
        }

        ringStart = back;
        cursor = back + lineGap;
    }

    // The main building at the back in the middle: between the buildings of the sides when it fits there
    for (int i : roles[(int)Role::Main])
    {
        float front = cursor;
        bool between = inner.empty() && innerFlanks.empty() && !asides.empty() &&
                       built[i].Width() <= 2.0f*(half - inset - asideWidth - houseGap);
        if (!asides.empty() && !between && inner.empty() && innerFlanks.empty())
            front = bandBack + lineGap;
        else if (between)
            front = bandFront;

        // A yard before it, and a raised one needs room for the slope up to it
        if (front > 0.0f)
            front += yardGap;

        front += climb({ i });
        put(i, 0.0f, front);
        cursor = built[i].max.y + lineGap;
    }

    // Outposts: one in the middle or a pair; a bridge carries the road over the river, the others guard its far end
    const std::vector<int>& fronts = roles[(int)Role::Front];
    float lineFront = siteFront < 1e8f ? siteFront : 0.0f;
    int bridge = -1;
    for (int i : fronts)
    {
        if (plans[i].layout == Layout::Bridge && bridge < 0)
            bridge = i;
    }

    if (bridge >= 0)
    {
        Turn(built[bridge], 1);
        float gap = (float)Math::Max(plans[bridge].gap, 3);
        put(bridge, 0.0f, lineFront - gap - built[bridge].Depth());
    }

    int guard = 0;
    for (int k = 0; k < (int)fronts.size(); k++)
    {
        int i = fronts[k];
        if (i == bridge)
            continue;

        if (bridge >= 0)
        {
            float x = Math::Max(built[bridge].Width()*0.5f, road) + 1.0f + built[i].Width()*0.5f;
            put(i, guard%2 == 0 ? -x : x, built[bridge].max.y + 0.5f);
            guard++;
            continue;
        }

        float gap = (float)Math::Max(plans[i].gap, 3);
        float front = lineFront - gap - built[i].Depth();
        bool pair = fronts.size() >= 2;
        float x = !pair ? plans[i].shift :
            (k%2 == 0 ? -1.0f : 1.0f)*Math::Max(half*0.55f, built[i].Width()*0.5f + road);
        put(i, x, front);
    }

    // Plain free structures stand where their plans say
    for (int i : roles[(int)Role::Free])
        put(i, plans[i].shift, plans[i].placed ? plans[i].front : cursor);

    // The walls round the main building from the towers of the inner line, and across behind it
    const std::vector<int>& ring = roles[(int)Role::InnerEnclosure];
    float ringEnd = siteBack + ringGap;
    for (int k = 0; k < (int)ring.size() && k < 3 && ringRight > ringLeft; k++)
    {
        int i = ring[k];
        StagePlan plan = plans[i];
        plan.span = 0;
        plan.width = k < 2 ? Math::Max(6, (int)std::ceil(ringEnd - ringStart) + 1) :
            Math::Max(6, (int)(ringRight - ringLeft) - 2);
        built[i] = BuildPart(seed, i, plan, k == 1 ? ring[0] : -1);
        Turn(built[i], k == 0 ? 3 : (k == 1 ? 1 : 2));
        if (k < 2)
            put(i, k == 0 ? ringLeft : ringRight, ringStart);
        else
            put(i, (ringLeft + ringRight)*0.5f, ringEnd - 0.5f);
    }

    // The walls round the site stand well out of the line's ends: a wide yard round what is to break
    const std::vector<int>& enclosure = roles[(int)Role::Enclosure];
    if (!enclosure.empty())
    {
        float lineLeft = left, lineRight = right;
        float siteHalf = Math::Max(half + Math::Clamp(half*0.6f, 6.0f, 11.0f), Math::Max(-lineLeft, lineRight) + 3.0f);
        float sideX = -siteHalf - 0.5f;
        float sideXRight = siteHalf + 0.5f;
        bool fronts = enclosure.size() >= 5;
        float start = fronts ? -faceOffset(enclosure[0]) :
                      flanks.size() >= 2 ? Math::Max(built[flanks[0]].max.y, built[flanks[1]].max.y) : lineBack;
        float back = siteBack + (ring.empty() ? 1.5f : lineGap*0.6f);
        float end = back;

        // Where the ground rises, walls close the low ground and end at the slope; the back wall is behind the highest
        int raised = -1;
        float raisedLeft = 1e9f, raisedRight = -1e9f;
        for (int i = 0; i < count; i++)
        {
            Role role = plans[i].role;
            if (role == Role::Enclosure || role == Role::Front || rise(i) <= lineRise + 4.5f)
                continue;

            raisedLeft = Math::Min(raisedLeft, built[i].min.x);
            raisedRight = Math::Max(raisedRight, built[i].max.x);
            if (role == Role::InnerEnclosure)
                continue;

            if (raised < 0 || rise(i) > rise(raised))
                raised = i;

            // Its yard, the apron before it and the slope down (Castle::LandPlateaus), in units
            float foot = built[i].min.y - 3.0f - 5.0f - Math::Max(10.0f, (rise(i) - lineRise)*climbGap) - 1.0f;
            end = Math::Min(end, Math::Max(foot, start + 6.0f));
        }

        if (raised >= 0 && enclosure.size() >= 3)
            plans[enclosure[2]].rise = rise(raised);

        for (int k = 0; k < (int)enclosure.size() && k < 5; k++)
        {
            int i = enclosure[k];
            StagePlan plan = plans[i];
            plan.span = 0;
            float outward = k == 3 ? lineLeft - joint - (sideX - 0.5f) : (sideXRight + 0.5f) - lineRight - joint;
            float across = raised >= 0 ? Math::Min(raisedRight - raisedLeft + 8.0f, sideXRight - sideX) :
                sideXRight - sideX;
            plan.width = k < 2 ? Math::Max(6, (int)std::ceil(end - start) + 1) :
                         k == 2 ? Math::Max(6, (int)across - 2) : Math::Max(2, (int)std::ceil(outward) + 1);
            built[i] = BuildPart(seed, i, plan, k == 1 ? enclosure[0] : (k == 4 ? enclosure[3] : -1));
            if (k == 0)
            {
                Turn(built[i], 3);
                put(i, sideX, start);
            }
            else if (k == 1)
            {
                Turn(built[i], 1);
                put(i, sideXRight, start);
            }
            else if (k == 2)
            {
                Turn(built[i], 2);
                if (raised >= 0)
                    put(i, (raisedLeft + raisedRight)*0.5f, back - 0.5f);
                else
                    put(i, (sideX + sideXRight)*0.5f, end - 0.5f);
            }
            else if (k == 3)
                put(i, lineLeft - joint - built[i].Width()*0.5f, -faceOffset(i));
            else
                put(i, lineRight + joint + built[i].Width()*0.5f, -faceOffset(i));
        }
    }

    for (int i = 0; i < count; i++)
    {
        CastlePartDef& part = mOut->parts[i];
        part.boundsMin = built[i].min;
        part.boundsMax = built[i].max;
        part.zoneMin = built[i].zoneMin;
        part.zoneMax = built[i].zoneMax;
        part.base = plans[i].rise;
        part.across = built[i].across;
        part.role = (int)plans[i].role;
    }
}

void CastleArchitect::AssignStages(const Vector<StagePlan>& plans)
{
    std::vector<int> keys;
    for (int i = 0; i < plans.Count(); i++)
        keys.push_back(plans[i].stage >= 0 ? plans[i].stage : 100000 + i);

    std::vector<int> sorted = keys;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

    mOut->stages.Clear();
    mOut->stages.Resize((int)sorted.size());
    Vector<bool> started;
    started.Resize((int)sorted.size());
    for (int i = 0; i < (int)sorted.size(); i++)
        started[i] = false;

    for (int pass = 0; pass < 2; pass++)
    {
        for (int i = 0; i < plans.Count(); i++)
        {
            int stage = (int)(std::lower_bound(sorted.begin(), sorted.end(), keys[i]) - sorted.begin());
            CastlePartDef& part = mOut->parts[i];
            part.stage = stage;

            // The framing walls count only for a stage of nothing else
            bool decor = plans[i].role == Role::Enclosure || plans[i].role == Role::InnerEnclosure;
            if (decor != (pass == 1) || (pass == 1 && started[stage]))
                continue;

            CastleStageDef& def = mOut->stages[stage];
            if (!started[stage])
            {
                def.boundsMin = part.boundsMin;
                def.boundsMax = part.boundsMax;
                def.zoneMin = part.zoneMin;
                def.zoneMax = part.zoneMax;
                def.base = part.base;
                def.name = part.name;
                started[stage] = true;
            }
            else
            {
                def.boundsMin = Vec3F(Math::Min(def.boundsMin.x, part.boundsMin.x),
                                      Math::Min(def.boundsMin.y, part.boundsMin.y),
                                      Math::Min(def.boundsMin.z, part.boundsMin.z));
                def.boundsMax = Vec3F(Math::Max(def.boundsMax.x, part.boundsMax.x),
                                      Math::Max(def.boundsMax.y, part.boundsMax.y),
                                      Math::Max(def.boundsMax.z, part.boundsMax.z));
                def.zoneMin = Vec3F(Math::Min(def.zoneMin.x, part.zoneMin.x), Math::Min(def.zoneMin.y, part.zoneMin.y),
                                    Math::Min(def.zoneMin.z, part.zoneMin.z));
                def.zoneMax = Vec3F(Math::Max(def.zoneMax.x, part.zoneMax.x), Math::Max(def.zoneMax.y, part.zoneMax.y),
                                    Math::Max(def.zoneMax.z, part.zoneMax.z));
                def.base = Math::Min(def.base, part.base);
                def.name += String("+") + part.name;
            }

            def.across = def.across || part.across;
        }
    }

    for (auto& piece : mOut->pieces)
        piece.stage = piece.part >= 0 && piece.part < mOut->parts.Count() ? mOut->parts[piece.part].stage : 0;
}
