% Regression cases found by the interpreter review. No hardware I/O.
clear;
kept=42; 'clear'; assert(kept==42);
'who'; 'whos'; 'return'; 'break'; 'continue'; 'syms';
assert(kept==42);
if 1
 'end'; 'else'; 'if'; 'for'; 'while';
 kept=7;
end
assert(kept==7);

A=[10 20 30 40]; assert(A(min(end,2))==20);
B=[2 3]; A(B(end))=77; assert(A(3)==77);
A(end)=88; assert(A(4)==88);
A=zeros(2,2); A(sum(double(')'))-40,1)=7;
assert(A(1,1)==7); assert(A(end-sum(double(')'))+40,1)==7);
R=[10 20 30]; C=R';
assert(size(R([1;2]))==[1 2]); assert(size(C([1 2]))==[2 1]);
assert(size(R(:))==[3 1]); assert(size(C(:))==[3 1]);
M=[10 20;30 40]; assert(M([1 3;2 4])==M);

1; assert(ans==1);
a=9; a; assert(ans==1);
[]; assert(numel(ans)==0); assert(size(ans)==[0 0]);
7; disp('void output'); assert(ans==7);
f=@()7; assert(f()==7);
@()8; g=ans; assert(g()==8);
f=@()'it''s'; assert(f()=='it''s');
assert(['it''s'-1]==double('it''s')-1);

assert(sum([])==0); assert(any([])==0); assert(all([])==1);
x=mean([]); assert(x~=x); x=median([]); assert(x~=x);
x=std([]); assert(x~=x);
assert(sum(zeros(0,3))==[0 0 0]);
x=mean(zeros(0,3)); assert(size(x)==[1 3]); assert(x~=x);
assert(numel(max(zeros(0,3)))==0);
assert(abs(std([1 2 3])-1)<0.0001);
assert(abs(std([1 2 3],1)-sqrt(2/3))<0.0001);
assert(abs(std([1 2 3],0,2)-1)<0.0001);
assert(max(abs(std([1 2;3 4],0,1)-[sqrt(2) sqrt(2)]))<0.0001);
assert(max(abs(std([1 2;3 4],1,2)-[0.5;0.5]))<0.0001);
assert(median([3e38 3e38])==3e38);
z=sort([3+4j 1j 2]); assert(z==[1j 2 3+4j]);
assert(sort([1 -1 -j j])==[-j 1 j -1]);
assert(sort([3 1 2],'descend')==[3 2 1]);

scale=2; f=@(x)scale*x; scale=3; assert(f(4)==8);
clear scale; assert(f(4)==8);
base=[10 20 30]; f=@(k)base(k); base(1)=99;
assert(f(1)==10); clear base; assert(f(3)==30);
original=@(x)x+1; chain=@(x)original(x)*2;
original=@(x)x+100; assert(chain(3)==8);
clear original; assert(chain(3)==8);
f=@(x)x+kept; kept=999; assert(f(1)==8);
r=linspace(-3e38,3e38,3); assert(r(1)==-3e38); assert(r(2)==0); assert(r(3)==3e38);
r=-3e38:3e38:3e38; assert(size(r)==[1 3]); assert(r(2)==0);

assert(max([2 NaN 1])==2); assert(min([2 NaN 1])==1);
x=median([1 2 NaN]); assert(x~=x);
x=max([NaN NaN]); assert(x~=x);
assert(max([1 NaN],[NaN 2])==[1 2]);
assert(min([1 NaN],[NaN 2])==[1 2]);
assert(min([-2 j],[1 2])==[1 j]);
assert(max([-2 j],[1 2])==[-2 2]);

A=[10 -2 30 -4]; mask=A>0;
assert(A(mask)==[10 30]); assert(size(A(mask'))==[1 2]);
A(mask)=7; assert(A==[7 -2 7 -4]);
A=[1 2;3 4]; assert(A(A>2)==[3;4]);
assert(size(A(A>99))==[0 1]);
A(A>2)=[8;9]; assert(A==[1 2;8 9]);
assert(A([false true],:)==[8 9]);
assert(A(:,[true false])==[1;8]);
A([false true],:)=5; assert(A==[1 2;5 5]);
assert(A([true false false false false])==1);
assert(numel(A(false))==0);
R=[10 20 30]; assert(R([true false true])==[10 30]);
assert(R(double([true true]))==[10 10]);
assert(R(+(R>0))==[10 10 10]);
mask=[true false true]; mask(2)=99; assert(R(mask)==R);
mask(:)=0; assert(numel(R(mask))==0);
mask=reshape([true false true false],2,2);
assert(A(mask)==[1;2]);
assert(R(any([true false true],1))==[10 30]);
assert(R(not([false true false]))==[10 30]);
assert(R(max([true false true],false))==[10 30]);
assert(R(min([true false true],true))==[10 30]);
assert(R(xor([true false false],[false false true]))==[10 30]);

assert(abs(str2double('  1,200.34  ')-1200.34)<0.001);
assert(str2double('-2.5e2')==-250);
assert(abs(str2double('3.14 + 2.7i')-(3.14+2.7j))<0.0001);
assert(str2double('-j')==-j); assert(str2double('2j-3')==-3+2j);
x=str2double('1+2'); assert(x~=x);
x=str2double('sin(1)'); assert(x~=x);
figure; x=str2double('plot(1:3)'); assert(x~=x);
assert(str2num('[1 2;3 4]')==[1 2;3 4]);
disp('INTERPRETER EDGE SCRIPT PASSED');
