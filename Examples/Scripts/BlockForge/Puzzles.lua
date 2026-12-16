-- Experimental orders are isolated from Career offers and the save decoder.
local Puzzles={}
local function puzzleCells(rows,waste)
    local cells={}
    for row,line in ipairs(rows) do
        for x=1,#line do
            if line:sub(x,x)=='#' then
                cells[#cells+1]={x-1,#rows-row,material=waste and 'standard' or nil,waste=waste}
            end
        end
    end
    return cells
end
local interlock=batch({
    {{0,0},{1,0},{1,1},{2,1}},{{0,0},{0,1},{1,1},{2,1}},{{0,0},{1,0},{2,0},{1,1}}
},{1,2,3})
local irregular=batch({
    {{0,1},{1,1},{2,1},{1,0}},{{0,0},{0,1},{1,1},{2,1}},{{0,1},{1,1},{2,1},{2,0}}
},{0,3,7})
local reshape=batch({
    {{0,0},{0,1},{0,2},{1,0}},{{0,0},{1,0},{2,0},{1,1}},{{0,0},{1,0},{1,1},{1,2}}
},{0,3,8})
local wideFirst=batch({
    {{0,0},{0,1},{0,2},{1,0}},{{1,0},{2,0},{0,1},{1,1}},{{0,0},{1,0},{1,1},{1,2}}
},{1,4,8})
local wideSecond=batch({
    {{0,0},{0,1},{1,1},{2,1}},{{0,0},{1,0},{1,1},{2,1}},{{0,0},{1,0},{2,0},{1,1}}
},{2,5,7})
local assembly=puzzleCells({'....#.....','...###....','..###.....','..#.......','..##......','.##.......'})
local irregularWaste=puzzleCells({'......#...','#.#.#####.'},true)
local function puzzle(id,name,description,hint,width,height,allocation,start,target,batches,random)
    return WorkOrders.Validate({
        Id=id,Name=name,Description=description,Hint=hint,Width=width,Height=height,
        Category='COMPONENT FABRICATION',Difficulty='EXPERIMENTAL',Start=start,Target=target,
        Allocation=allocation,RequiredReserve=0,Pay=0,EfficiencyBonus=0,Recovery=0.6,
        RandomDelivery=random,Seed=1907,Constraints={MinSize=4,MaxSize=4,MinBatch=3,MaxWidth=4,MaxHeight=4},
        Reference={Batches=batches,Expenditure=#batches*12}
    })
end
Puzzles.Orders={
    puzzle('puzzle-01','Interlocking Assembly','Stack three interlocking components in sequence.',
        'Build a rising zigzag at column 1, then a left-foot bridge at 2, then a T at 3.',10,20,12,{},assembly,{interlock},false),
    puzzle('puzzle-02','Irregular Reclamation','Fill the irregular gaps and clear all waste.',
        'Use three top bars with feet at their middle, left and right. Drop at columns 0, 3 and 7 respectively.',
        10,20,12,irregularWaste,{}, {irregular},true),
    puzzle('puzzle-03','Reclaim and Reshape','Use a clear to trim components into the final product.',
        'Fill the floor with an L at 0, a T at 3 and a mirrored L at 8.',10,20,12,
        puzzleCells({'..#...##..'},true),puzzleCells({'#........#','#...#....#'}),{reshape},true),
    puzzle('puzzle-04','Wide Chamber Construction','Plan two ordered batches across a wider chamber.',
        'First use columns 1, 4 and 8. The second batch lands at 2, 5 and 7.',14,14,24,{},
        puzzleCells({'........#.....','.......###....','......##......','.######..#....','.##.##...#....','.##..##.##....'}),
        {wideFirst,wideSecond},false),
    puzzle('puzzle-05','Reclamation and Assembly','Recover the stock for a second, ordered assembly batch.',
        'Clear the irregular gaps at 0, 3 and 7. Assemble the zigzag, bridge and T at 1, 2 and 3.',
        10,20,12,irregularWaste,assembly,{irregular,interlock},false)
}
function Puzzles.Config(order,overrides)
    local c=WorkOrders.Config(order,0)
    c.RecoveryUnits=nil
    for _,key in ipairs({'Width','Height','FallSeconds','RandomDelivery','Seed','MinBatch','MinSize','MaxSize'}) do
        if overrides[key]~=nil then c[key]=overrides[key] end
    end
    if c.MinSize>math.min(c.Width,c.MaxWidth)*math.min(c.Height,c.MaxHeight) then return nil end
    c.Developer=nil
    return configuration(c)
end
function Puzzles.Fits(order,c)
    if not c then return false end
    for _,cells in ipairs({order.Start,order.Target}) do
        for _,p in ipairs(cells) do
            if p[1]>=c.Width or p[2]>=c.Height then return false end
        end
    end
    return c.StartingMaterial>=c.MinBatch*c.MinSize*c.CellCost
end
