-- Hand-authored definitions. Reference batches describe real fabrication shapes and destination columns.
local WorkOrders={Training={},Jobs={}}
local function integer(value,minimum,maximum)
    return type(value)=='number' and value==math.floor(value) and value>=minimum and value<=maximum
end
function WorkOrders.Config(order,reserve)
    local values={Width=order.Width,Height=order.Height,StartingMaterial=order.Allocation+(reserve or 0),
        Seed=order.Seed,Recovery=order.Recovery,RandomDelivery=order.RandomDelivery}
    for k,v in pairs(order.Constraints) do values[k]=v end
    return configuration(values)
end
function WorkOrders.Validate(order)
    assert(type(order)=='table' and type(order.Id)=='string' and #order.Id>0 and #order.Id<=64,'Invalid work order ID')
    for _,key in ipairs({'Name','Description','Hint','Difficulty'}) do
        assert(type(order[key])=='string' and #order[key]>0 and #order[key]<=500,'Invalid work order text '..key)
    end
    assert(order.Category=='TRAINING' or order.Category=='MATERIAL RECLAMATION' or order.Category=='COMPONENT FABRICATION','Invalid category')
    assert(integer(order.Width,1,20) and integer(order.Height,4,30),'Invalid work order dimensions')
    for _,key in ipairs({'Allocation','RequiredReserve','Pay','EfficiencyBonus','Seed'}) do assert(integer(order[key],0,1000000),'Invalid work order resource '..key) end
    assert(type(order.RandomDelivery)=='boolean' and type(order.Recovery)=='number' and order.Recovery>=0 and order.Recovery<=1,'Invalid delivery/recovery')
    assert(type(order.Constraints)=='table','Missing fabrication constraints')
    -- Only real supported equipment constraints; economic mode rules cannot be overridden by a definition.
    local allowed={Grid=true,MinSize=true,MaxSize=true,MaxWidth=true,MaxHeight=true,MinBatch=true,CellCost=true,Capacity=true}
    for key in pairs(order.Constraints) do assert(allowed[key],'Unsupported work order constraint') end
    local c=WorkOrders.Config(order,order.RequiredReserve)
    assert(c.StartingMaterial>=c.MinBatch*c.MinSize*c.CellCost,'Allocation cannot fund the first batch')
    local function cells(list,target)
        assert(type(list)=='table','Missing board cells')
        local seen,rows={},{}
        for _,p in ipairs(list) do
            assert(type(p)=='table' and integer(p[1],0,order.Width-1) and integer(p[2],0,order.Height-1),'Invalid board cell')
            local key=p[2]*order.Width+p[1]
            assert(not seen[key],'Duplicate board cell'); seen[key]=true
            rows[p[2]]=(rows[p[2]] or 0)+1
            if not target then
                assert(p.material=='standard' and type(p.waste)=='boolean','Unsupported starting material')
            end
        end
        if target then for _,count in pairs(rows) do assert(count<order.Width,'Full target row is not stable') end end
    end
    cells(order.Start,false); cells(order.Target,true)
    assert(type(order.Reference)=='table' and type(order.Reference.Batches)=='table' and #order.Reference.Batches>=1,'Missing reference solution')
    local expenditure=0
    for _,batch in ipairs(order.Reference.Batches) do
        assert(#batch>=c.MinBatch and #batch<=c.Capacity,'Invalid reference batch')
        for _,piece in ipairs(batch) do
            local valid,_,shape=Geometry.Validate(piece.Cells,c)
            assert(valid and integer(piece.X,0,order.Width-1),'Invalid reference piece')
            local _,w=Geometry.Normalize(shape); assert(piece.X+w<=order.Width,'Reference destination outside board')
            expenditure=expenditure+#shape*c.CellCost
        end
    end
    assert(expenditure==order.Reference.Expenditure,'Reference expenditure mismatch')
    local total=#order.Start+expenditure/c.CellCost-#order.Target
    assert(total>=0 and total%order.Width==0,'Material conservation makes target impossible')
    return order
end
local square={{0,0},{1,0},{0,1},{1,1}}
local elbow={{0,0},{1,0},{0,1},{0,2}}
local horizontal={{0,0},{1,0},{2,0},{3,0}}
local vertical={{0,0},{0,1},{0,2},{0,3}}
local function batch(shapes,columns)
    local result={}
    for i,shape in ipairs(shapes) do result[i]={Cells=shape,X=columns[i]} end
    return result
end
local product=batch({square,elbow,horizontal},{0,3,6})
local squares=batch({square,square,square},{0,4,8})
local rods=batch({vertical,vertical,vertical},{1,4,8})
local function target(batches)
    local result={}
    for level,b in ipairs(batches) do
        for _,piece in ipairs(b) do for _,p in ipairs(piece.Cells) do result[#result+1]={piece.X+p[1],p[2]+(level-1)*2} end end
    end
    return result
end
local function waste(rows,holes)
    local result={}
    for y=0,rows-1 do for x=0,9 do if not holes[x] then result[#result+1]={x,y,material='standard',waste=true} end end end
    return result
end
local gaps=waste(2,{[0]=true,[1]=true,[4]=true,[5]=true,[8]=true,[9]=true})
local rodGaps=waste(4,{[1]=true,[4]=true,[8]=true})
local function define(id,name,category,start,goal,batches,allocation,reserve,pay,bonus,description,hint)
    local order={Id=id,Name=name,Category=category,Start=start,Target=goal,Width=10,Height=20,
        Allocation=allocation,RequiredReserve=reserve,Pay=pay,EfficiencyBonus=bonus,Description=description,Hint=hint,
        Difficulty=category=='TRAINING' and 'TRAINING' or reserve>0 and 'MODERATE' or 'EASY',Recovery=0.6,
        RandomDelivery=true,Seed=1907,Constraints={MinSize=4,MaxSize=4,MinBatch=3,MaxWidth=4,MaxHeight=4},
        Reference={Batches=batches,Expenditure=#batches*12}}
    return WorkOrders.Validate(order)
end
WorkOrders.Training={
    define('training-01','BASIC FABRICATION','TRAINING',{},target({product}),{product},12,0,0,0,
        'BUILD THREE SEPARATE PRODUCTS TO MATCH THE BLUEPRINT',
        'SQUARE AT COLUMN 0  L AT 3  HORIZONTAL LINE AT 6  COLUMNS START AT ZERO'),
    define('training-02','RECLAMATION TRAINING','TRAINING',gaps,{}, {squares},12,0,0,0,
        'FILL THREE GAPS AND RETURN THE CHAMBER TO EMPTY',
        'THREE SQUARES AT COLUMNS 0 4 AND 8 CLEAR TWO ROWS'),
    define('training-03','COMPLETE WORK ORDER','TRAINING',gaps,target({product}),{squares,product},12,0,0,0,
        'RECLAIM THE WASTE THEN BUILD THE FINISHED PRODUCT',
        'FIRST THREE SQUARES AT 0 4 8  THEN SQUARE AT 0 L AT 3 LINE AT 6')
}
WorkOrders.Jobs={
    define('reclaim-gaps','GAP RECLAMATION','MATERIAL RECLAMATION',gaps,{}, {squares},12,0,20,5,
        'CLEAR OLD STOCK USING COMPANY MATERIAL  ZERO RESERVE REQUIRED',
        'THREE SQUARES AT COLUMNS 0 4 AND 8'),
    define('fabricate-assembly','SEPARATE ASSEMBLY','COMPONENT FABRICATION',{},target({product}),{product},12,0,60,15,
        'BUILD A SQUARE AN L AND A STRAIGHT COMPONENT',
        'SQUARE AT 0 L AT 3 HORIZONTAL LINE AT 6'),
    define('fabricate-stacks','TWIN LEVEL ASSEMBLY','COMPONENT FABRICATION',{},target({squares,squares}),{squares,squares},12,12,100,20,
        'BUILD THREE FOUR CELL HIGH COLUMNS  USE TWELVE RESERVE MATERIAL',
        'TWO BATCHES OF SQUARES AT COLUMNS 0 4 AND 8'),
    define('reclaim-slots','DEEP SLOT RECLAMATION','MATERIAL RECLAMATION',rodGaps,{}, {rods},12,0,30,5,
        'RECLAIM FOUR ROWS OF WASTE FOR A STRONG MATERIAL RETURN',
        'THREE VERTICAL FOUR CELL RODS AT COLUMNS 1 4 AND 8')
}
