--------------------------------------------------------------------------------
--                RightShifterSticky53_by_max_55_Freq100_uid4
-- VHDL generated for DummyFPGA @ 100MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Bogdan Pasca (2008-2011), Florent de Dinechin (2008-2019)
--------------------------------------------------------------------------------
-- Pipeline depth: 0 cycles
-- Clock period (ns): 10
-- Target frequency (MHz): 100
-- Input signals: X S
-- Output signals: R Sticky
--  approx. input signal timings: X: (c0, 2.420000ns)S: (c0, 3.000000ns)
--  approx. output signal timings: R: (c0, 4.650000ns)Sticky: (c0, 7.010000ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity RightShifterSticky53_by_max_55_Freq100_uid4 is
    port (clk : in std_logic;
          X : in  std_logic_vector(52 downto 0);
          S : in  std_logic_vector(5 downto 0);
          R : out  std_logic_vector(54 downto 0);
          Sticky : out  std_logic   );
end entity;

architecture arch of RightShifterSticky53_by_max_55_Freq100_uid4 is
signal ps :  std_logic_vector(5 downto 0);
   -- timing of ps: (c0, 3.000000ns)
signal Xpadded :  std_logic_vector(54 downto 0);
   -- timing of Xpadded: (c0, 2.420000ns)
signal level6 :  std_logic_vector(54 downto 0);
   -- timing of level6: (c0, 2.420000ns)
signal stk5 :  std_logic;
   -- timing of stk5: (c0, 3.620000ns)
signal level5 :  std_logic_vector(54 downto 0);
   -- timing of level5: (c0, 3.000000ns)
signal stk4 :  std_logic;
   -- timing of stk4: (c0, 4.210000ns)
signal level4 :  std_logic_vector(54 downto 0);
   -- timing of level4: (c0, 3.550000ns)
signal stk3 :  std_logic;
   -- timing of stk3: (c0, 4.780000ns)
signal level3 :  std_logic_vector(54 downto 0);
   -- timing of level3: (c0, 3.550000ns)
signal stk2 :  std_logic;
   -- timing of stk2: (c0, 5.340000ns)
signal level2 :  std_logic_vector(54 downto 0);
   -- timing of level2: (c0, 4.100000ns)
signal stk1 :  std_logic;
   -- timing of stk1: (c0, 5.900000ns)
signal level1 :  std_logic_vector(54 downto 0);
   -- timing of level1: (c0, 4.100000ns)
signal stk0 :  std_logic;
   -- timing of stk0: (c0, 6.460000ns)
signal level0 :  std_logic_vector(54 downto 0);
   -- timing of level0: (c0, 4.650000ns)
signal stk :  std_logic;
   -- timing of stk: (c0, 7.010000ns)
begin
   ps<= S;
   Xpadded <= X&(1 downto 0 => '0');
   level6<= Xpadded;
   stk5 <= '1' when (level6(31 downto 0)/="00000000000000000000000000000000" and ps(5)='1')   else '0';
   level5 <=  level6 when  ps(5)='0'    else (31 downto 0 => '0') & level6(54 downto 32);
   stk4 <= '1' when (level5(15 downto 0)/="0000000000000000" and ps(4)='1') or stk5 ='1'   else '0';
   level4 <=  level5 when  ps(4)='0'    else (15 downto 0 => '0') & level5(54 downto 16);
   stk3 <= '1' when (level4(7 downto 0)/="00000000" and ps(3)='1') or stk4 ='1'   else '0';
   level3 <=  level4 when  ps(3)='0'    else (7 downto 0 => '0') & level4(54 downto 8);
   stk2 <= '1' when (level3(3 downto 0)/="0000" and ps(2)='1') or stk3 ='1'   else '0';
   level2 <=  level3 when  ps(2)='0'    else (3 downto 0 => '0') & level3(54 downto 4);
   stk1 <= '1' when (level2(1 downto 0)/="00" and ps(1)='1') or stk2 ='1'   else '0';
   level1 <=  level2 when  ps(1)='0'    else (1 downto 0 => '0') & level2(54 downto 2);
   stk0 <= '1' when (level1(0 downto 0)/="0" and ps(0)='1') or stk1 ='1'   else '0';
   level0 <=  level1 when  ps(0)='0'    else (0 downto 0 => '0') & level1(54 downto 1);
   stk <= stk0;
   R <= level0;
   Sticky <= stk;
end architecture;

--------------------------------------------------------------------------------
--                          IntAdder_56_Freq100_uid6
-- VHDL generated for DummyFPGA @ 100MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Bogdan Pasca, Florent de Dinechin (2008-2016)
--------------------------------------------------------------------------------
-- Pipeline depth: 0 cycles
-- Clock period (ns): 10
-- Target frequency (MHz): 100
-- Input signals: X Y Cin
-- Output signals: R
--  approx. input signal timings: X: (c0, 1.870000ns)Y: (c0, 5.200000ns)Cin: (c0, 7.560000ns)
--  approx. output signal timings: R: (c0, 9.110000ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity IntAdder_56_Freq100_uid6 is
    port (clk : in std_logic;
          X : in  std_logic_vector(55 downto 0);
          Y : in  std_logic_vector(55 downto 0);
          Cin : in  std_logic;
          R : out  std_logic_vector(55 downto 0)   );
end entity;

architecture arch of IntAdder_56_Freq100_uid6 is
signal Rtmp :  std_logic_vector(55 downto 0);
   -- timing of Rtmp: (c0, 9.110000ns)
begin
   Rtmp <= X + Y + Cin;
   R <= Rtmp;
end architecture;

--------------------------------------------------------------------------------
--                     Normalizer_Z_57_57_57_Freq100_uid8
-- VHDL generated for DummyFPGA @ 100MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Florent de Dinechin, (2007-2020)
--------------------------------------------------------------------------------
-- Pipeline depth: 1 cycles
-- Clock period (ns): 10
-- Target frequency (MHz): 100
-- Input signals: X
-- Output signals: Count R
--  approx. input signal timings: X: (c0, 9.110000ns)
--  approx. output signal timings: Count: (c1, 5.520000ns)R: (c1, 6.070000ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity Normalizer_Z_57_57_57_Freq100_uid8 is
    port (clk : in std_logic;
          X : in  std_logic_vector(56 downto 0);
          Count : out  std_logic_vector(5 downto 0);
          R : out  std_logic_vector(56 downto 0)   );
end entity;

architecture arch of Normalizer_Z_57_57_57_Freq100_uid8 is
signal level6, level6_d1 :  std_logic_vector(56 downto 0);
   -- timing of level6: (c0, 9.110000ns)
signal count5, count5_d1 :  std_logic;
   -- timing of count5: (c0, 9.730000ns)
signal level5 :  std_logic_vector(56 downto 0);
   -- timing of level5: (c1, 0.480000ns)
signal count4 :  std_logic;
   -- timing of count4: (c1, 1.070000ns)
signal level4 :  std_logic_vector(56 downto 0);
   -- timing of level4: (c1, 1.620000ns)
signal count3 :  std_logic;
   -- timing of count3: (c1, 2.190000ns)
signal level3 :  std_logic_vector(56 downto 0);
   -- timing of level3: (c1, 2.740000ns)
signal count2 :  std_logic;
   -- timing of count2: (c1, 3.300000ns)
signal level2 :  std_logic_vector(56 downto 0);
   -- timing of level2: (c1, 3.850000ns)
signal count1 :  std_logic;
   -- timing of count1: (c1, 4.410000ns)
signal level1 :  std_logic_vector(56 downto 0);
   -- timing of level1: (c1, 4.960000ns)
signal count0 :  std_logic;
   -- timing of count0: (c1, 5.520000ns)
signal level0 :  std_logic_vector(56 downto 0);
   -- timing of level0: (c1, 6.070000ns)
signal sCount :  std_logic_vector(5 downto 0);
   -- timing of sCount: (c1, 5.520000ns)
begin
   process(clk)
      begin
         if clk'event and clk = '1' then
            level6_d1 <=  level6;
            count5_d1 <=  count5;
         end if;
      end process;
   level6 <= X ;
   count5<= '1' when level6(56 downto 25) = (56 downto 25=>'0') else '0';
   level5<= level6_d1(56 downto 0) when count5_d1='0' else level6_d1(24 downto 0) & (31 downto 0 => '0');

   count4<= '1' when level5(56 downto 41) = (56 downto 41=>'0') else '0';
   level4<= level5(56 downto 0) when count4='0' else level5(40 downto 0) & (15 downto 0 => '0');

   count3<= '1' when level4(56 downto 49) = (56 downto 49=>'0') else '0';
   level3<= level4(56 downto 0) when count3='0' else level4(48 downto 0) & (7 downto 0 => '0');

   count2<= '1' when level3(56 downto 53) = (56 downto 53=>'0') else '0';
   level2<= level3(56 downto 0) when count2='0' else level3(52 downto 0) & (3 downto 0 => '0');

   count1<= '1' when level2(56 downto 55) = (56 downto 55=>'0') else '0';
   level1<= level2(56 downto 0) when count1='0' else level2(54 downto 0) & (1 downto 0 => '0');

   count0<= '1' when level1(56 downto 56) = (56 downto 56=>'0') else '0';
   level0<= level1(56 downto 0) when count0='0' else level1(55 downto 0) & (0 downto 0 => '0');

   R <= level0;
   sCount <= count5_d1 & count4 & count3 & count2 & count1 & count0;
   Count <= sCount;
end architecture;

--------------------------------------------------------------------------------
--                         IntAdder_66_Freq100_uid11
-- VHDL generated for DummyFPGA @ 100MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Bogdan Pasca, Florent de Dinechin (2008-2016)
--------------------------------------------------------------------------------
-- Pipeline depth: 1 cycles
-- Clock period (ns): 10
-- Target frequency (MHz): 100
-- Input signals: X Y Cin
-- Output signals: R
--  approx. input signal timings: X: (c1, 6.640000ns)Y: (c0, 0.000000ns)Cin: (c1, 6.620000ns)
--  approx. output signal timings: R: (c1, 8.290000ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity IntAdder_66_Freq100_uid11 is
    port (clk : in std_logic;
          X : in  std_logic_vector(65 downto 0);
          Y : in  std_logic_vector(65 downto 0);
          Cin : in  std_logic;
          R : out  std_logic_vector(65 downto 0)   );
end entity;

architecture arch of IntAdder_66_Freq100_uid11 is
signal Rtmp :  std_logic_vector(65 downto 0);
   -- timing of Rtmp: (c1, 8.290000ns)
signal Y_d1 :  std_logic_vector(65 downto 0);
   -- timing of Y: (c0, 0.000000ns)
begin
   process(clk)
      begin
         if clk'event and clk = '1' then
            Y_d1 <=  Y;
         end if;
      end process;
   Rtmp <= X + Y_d1 + Cin;
   R <= Rtmp;
end architecture;

--------------------------------------------------------------------------------
--                          FPAdd_11_52_Freq100_uid2
-- VHDL generated for DummyFPGA @ 100MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Florent de Dinechin, Bogdan Pasca (2010-2017)
--------------------------------------------------------------------------------
-- Pipeline depth: 1 cycles
-- Clock period (ns): 10
-- Target frequency (MHz): 100
-- Input signals: X Y
-- Output signals: R
--  approx. input signal timings: X: (c0, 0.000000ns)Y: (c0, 0.000000ns)
--  approx. output signal timings: R: (c1, 9.390000ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity FPAdd_11_52_Freq100_uid2 is
    port (clk : in std_logic;
          X : in  std_logic_vector(11+52+2 downto 0);
          Y : in  std_logic_vector(11+52+2 downto 0);
          R : out  std_logic_vector(11+52+2 downto 0)   );
end entity;

architecture arch of FPAdd_11_52_Freq100_uid2 is
   component RightShifterSticky53_by_max_55_Freq100_uid4 is
      port ( clk : in std_logic;
             X : in  std_logic_vector(52 downto 0);
             S : in  std_logic_vector(5 downto 0);
             R : out  std_logic_vector(54 downto 0);
             Sticky : out  std_logic   );
   end component;

   component IntAdder_56_Freq100_uid6 is
      port ( clk : in std_logic;
             X : in  std_logic_vector(55 downto 0);
             Y : in  std_logic_vector(55 downto 0);
             Cin : in  std_logic;
             R : out  std_logic_vector(55 downto 0)   );
   end component;

   component Normalizer_Z_57_57_57_Freq100_uid8 is
      port ( clk : in std_logic;
             X : in  std_logic_vector(56 downto 0);
             Count : out  std_logic_vector(5 downto 0);
             R : out  std_logic_vector(56 downto 0)   );
   end component;

   component IntAdder_66_Freq100_uid11 is
      port ( clk : in std_logic;
             X : in  std_logic_vector(65 downto 0);
             Y : in  std_logic_vector(65 downto 0);
             Cin : in  std_logic;
             R : out  std_logic_vector(65 downto 0)   );
   end component;

signal excExpFracX :  std_logic_vector(64 downto 0);
   -- timing of excExpFracX: (c0, 0.000000ns)
signal excExpFracY :  std_logic_vector(64 downto 0);
   -- timing of excExpFracY: (c0, 0.000000ns)
signal swap :  std_logic;
   -- timing of swap: (c0, 1.320000ns)
signal eXmeY :  std_logic_vector(10 downto 0);
   -- timing of eXmeY: (c0, 1.110000ns)
signal eYmeX :  std_logic_vector(10 downto 0);
   -- timing of eYmeX: (c0, 1.110000ns)
signal expDiff :  std_logic_vector(10 downto 0);
   -- timing of expDiff: (c0, 1.870000ns)
signal newX :  std_logic_vector(65 downto 0);
   -- timing of newX: (c0, 1.870000ns)
signal newY :  std_logic_vector(65 downto 0);
   -- timing of newY: (c0, 1.870000ns)
signal expX :  std_logic_vector(10 downto 0);
   -- timing of expX: (c0, 1.870000ns)
signal excX :  std_logic_vector(1 downto 0);
   -- timing of excX: (c0, 1.870000ns)
signal excY :  std_logic_vector(1 downto 0);
   -- timing of excY: (c0, 1.870000ns)
signal signX :  std_logic;
   -- timing of signX: (c0, 1.870000ns)
signal signY :  std_logic;
   -- timing of signY: (c0, 1.870000ns)
signal EffSub, EffSub_d1 :  std_logic;
   -- timing of EffSub: (c0, 2.420000ns)
signal sXsYExnXY :  std_logic_vector(5 downto 0);
   -- timing of sXsYExnXY: (c0, 1.870000ns)
signal sdExnXY :  std_logic_vector(3 downto 0);
   -- timing of sdExnXY: (c0, 1.870000ns)
signal fracY :  std_logic_vector(52 downto 0);
   -- timing of fracY: (c0, 2.420000ns)
signal excRt, excRt_d1 :  std_logic_vector(1 downto 0);
   -- timing of excRt: (c0, 2.470000ns)
signal signR, signR_d1 :  std_logic;
   -- timing of signR: (c0, 2.420000ns)
signal shiftedOut :  std_logic;
   -- timing of shiftedOut: (c0, 2.450000ns)
signal shiftVal :  std_logic_vector(5 downto 0);
   -- timing of shiftVal: (c0, 3.000000ns)
signal shiftedFracY :  std_logic_vector(54 downto 0);
   -- timing of shiftedFracY: (c0, 4.650000ns)
signal sticky :  std_logic;
   -- timing of sticky: (c0, 7.010000ns)
signal fracYpad :  std_logic_vector(55 downto 0);
   -- timing of fracYpad: (c0, 4.650000ns)
signal EffSubVector :  std_logic_vector(55 downto 0);
   -- timing of EffSubVector: (c0, 2.420000ns)
signal fracYpadXorOp :  std_logic_vector(55 downto 0);
   -- timing of fracYpadXorOp: (c0, 5.200000ns)
signal fracXpad :  std_logic_vector(55 downto 0);
   -- timing of fracXpad: (c0, 1.870000ns)
signal cInSigAdd :  std_logic;
   -- timing of cInSigAdd: (c0, 7.560000ns)
signal fracAddResult :  std_logic_vector(55 downto 0);
   -- timing of fracAddResult: (c0, 9.110000ns)
signal fracSticky :  std_logic_vector(56 downto 0);
   -- timing of fracSticky: (c0, 9.110000ns)
signal nZerosNew :  std_logic_vector(5 downto 0);
   -- timing of nZerosNew: (c1, 5.520000ns)
signal shiftedFrac :  std_logic_vector(56 downto 0);
   -- timing of shiftedFrac: (c1, 6.070000ns)
signal extendedExpInc, extendedExpInc_d1 :  std_logic_vector(11 downto 0);
   -- timing of extendedExpInc: (c0, 2.980000ns)
signal updatedExp :  std_logic_vector(12 downto 0);
   -- timing of updatedExp: (c1, 6.640000ns)
signal eqdiffsign :  std_logic;
   -- timing of eqdiffsign: (c1, 5.520000ns)
signal expFrac :  std_logic_vector(65 downto 0);
   -- timing of expFrac: (c1, 6.640000ns)
signal stk :  std_logic;
   -- timing of stk: (c1, 6.070000ns)
signal rnd :  std_logic;
   -- timing of rnd: (c1, 6.070000ns)
signal lsb :  std_logic;
   -- timing of lsb: (c1, 6.070000ns)
signal needToRound :  std_logic;
   -- timing of needToRound: (c1, 6.620000ns)
signal RoundedExpFrac :  std_logic_vector(65 downto 0);
   -- timing of RoundedExpFrac: (c1, 8.290000ns)
signal upExc :  std_logic_vector(1 downto 0);
   -- timing of upExc: (c1, 8.290000ns)
signal fracR :  std_logic_vector(51 downto 0);
   -- timing of fracR: (c1, 8.290000ns)
signal expR :  std_logic_vector(10 downto 0);
   -- timing of expR: (c1, 8.290000ns)
signal exExpExc :  std_logic_vector(3 downto 0);
   -- timing of exExpExc: (c1, 8.290000ns)
signal excRt2 :  std_logic_vector(1 downto 0);
   -- timing of excRt2: (c1, 8.840000ns)
signal excR :  std_logic_vector(1 downto 0);
   -- timing of excR: (c1, 9.390000ns)
signal signR2 :  std_logic;
   -- timing of signR2: (c1, 6.070000ns)
signal computedR :  std_logic_vector(65 downto 0);
   -- timing of computedR: (c1, 9.390000ns)
begin
   process(clk)
      begin
         if clk'event and clk = '1' then
            EffSub_d1 <=  EffSub;
            excRt_d1 <=  excRt;
            signR_d1 <=  signR;
            extendedExpInc_d1 <=  extendedExpInc;
         end if;
      end process;
   excExpFracX <= X(65 downto 64) & X(62 downto 0);
   excExpFracY <= Y(65 downto 64) & Y(62 downto 0);
   swap <= '1' when excExpFracX < excExpFracY else '0';
   -- exponent difference
   eXmeY <= (X(62 downto 52)) - (Y(62 downto 52));
   eYmeX <= (Y(62 downto 52)) - (X(62 downto 52));
   expDiff <= eXmeY when swap = '0' else eYmeX;
   -- input swap so that |X|>|Y|
   newX <= X when swap = '0' else Y;
   newY <= Y when swap = '0' else X;
   -- now we decompose the inputs into their sign, exponent, fraction
   expX<= newX(62 downto 52);
   excX<= newX(65 downto 64);
   excY<= newY(65 downto 64);
   signX<= newX(63);
   signY<= newY(63);
   EffSub <= signX xor signY;
   sXsYExnXY <= signX & signY & excX & excY;
   sdExnXY <= excX & excY;
   fracY <= "00000000000000000000000000000000000000000000000000000" when excY="00" else ('1' & newY(51 downto 0));
   -- Exception management logic
   with sXsYExnXY  select  
   excRt <= "00" when "000000"|"010000"|"100000"|"110000",
      "01" when "000101"|"010101"|"100101"|"110101"|"000100"|"010100"|"100100"|"110100"|"000001"|"010001"|"100001"|"110001",
      "10" when "111010"|"001010"|"001000"|"011000"|"101000"|"111000"|"000010"|"010010"|"100010"|"110010"|"001001"|"011001"|"101001"|"111001"|"000110"|"010110"|"100110"|"110110", 
      "11" when others;
   signR<= '0' when (sXsYExnXY="100000" or sXsYExnXY="010000") else signX;
   shiftedOut <= '1' when (expDiff > 54) else '0';
   shiftVal <= expDiff(5 downto 0) when shiftedOut='0' else CONV_STD_LOGIC_VECTOR(55,6);
   RightShifterComponent: RightShifterSticky53_by_max_55_Freq100_uid4
      port map ( clk  => clk,
                 S => shiftVal,
                 X => fracY,
                 R => shiftedFracY,
                 Sticky => sticky);
   fracYpad <= "0" & shiftedFracY;
   EffSubVector <= (55 downto 0 => EffSub);
   fracYpadXorOp <= fracYpad xor EffSubVector;
   fracXpad <= "01" & (newX(51 downto 0)) & "00";
   cInSigAdd <= EffSub and not sticky; -- if we subtract and the sticky was one, some of the negated sticky bits would have absorbed this carry 
   fracAdder: IntAdder_56_Freq100_uid6
      port map ( clk  => clk,
                 Cin => cInSigAdd,
                 X => fracXpad,
                 Y => fracYpadXorOp,
                 R => fracAddResult);
   fracSticky<= fracAddResult & sticky; 
   LZCAndShifter: Normalizer_Z_57_57_57_Freq100_uid8
      port map ( clk  => clk,
                 X => fracSticky,
                 Count => nZerosNew,
                 R => shiftedFrac);
   extendedExpInc<= ("0" & expX) + '1';
   updatedExp <= ("0" &extendedExpInc_d1) - ("0000000" & nZerosNew);
   eqdiffsign <= '1' when nZerosNew="111111" else '0';
   expFrac<= updatedExp & shiftedFrac(55 downto 3);
   stk<= shiftedFrac(2) or shiftedFrac(1) or shiftedFrac(0);
   rnd<= shiftedFrac(3);
   lsb<= shiftedFrac(4);
   needToRound<= '1' when (rnd='1' and stk='1') or (rnd='1' and stk='0' and lsb='1')
  else '0';
   roundingAdder: IntAdder_66_Freq100_uid11
      port map ( clk  => clk,
                 Cin => needToRound,
                 X => expFrac,
                 Y => "000000000000000000000000000000000000000000000000000000000000000000",
                 R => RoundedExpFrac);
   -- possible update to exception bits
   upExc <= RoundedExpFrac(65 downto 64);
   fracR <= RoundedExpFrac(52 downto 1);
   expR <= RoundedExpFrac(63 downto 53);
   exExpExc <= upExc & excRt_d1;
   with exExpExc  select  
   excRt2<= "00" when "0000"|"0100"|"1000"|"1100"|"1001"|"1101",
      "01" when "0001",
      "10" when "0010"|"0110"|"1010"|"1110"|"0101",
      "11" when others;
   excR <= "00" when (eqdiffsign='1' and EffSub_d1='1'  and not(excRt_d1="11")) else excRt2;
   signR2 <= '0' when (eqdiffsign='1' and EffSub_d1='1') else signR_d1;
   computedR <= excR & signR2 & expR & fracR;
   R <= computedR;
end architecture;

