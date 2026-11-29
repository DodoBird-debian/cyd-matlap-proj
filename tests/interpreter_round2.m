% Second review: precedence, skipped operands, output provenance and loop types.
clear;
assert(2^3^2==64); assert(2^(3^2)==512);
assert([2 3].^2.^3==[64 729]);
assert(-2^2==-4); assert((-2)^2==4); assert(2^-2==0.25);
assert(num2str(+'A')=='65'); assert(num2str(-'A')=='-65');
A=[1 2;3 4]; assert(A^2'==[7 15;10 22]);
assert(A.^2'==[1 9;4 16]);
assert(A'^2==[7 15;10 22]);
z=[1+j 2;3 4-j]; assert(z^2'==(z^2)');
assert(z.^2.'==(z.^2).');

R=[10 20]; selected=0;
for mask=[true false]
 selected=selected+numel(R(mask));
end
assert(selected==1);
for letter='ab'
 last=letter;
end
assert(last=='b');
for column=[true false;false true]
 assert(numel(R(column))==1);
end

assert([1 true || missing 2]==[1 1 2]);
assert([1 false && missing 2]==[1 0 2]);
assert([true || missing -2]==[1 -2]);
assert([false && missing +2]==[0 2]);
assert(true || missing(unknown(1),A(999)));
assert((false && missing(unknown(1),A(999)))==false);
assert(true || 1/0); assert((false && sqrt(missing))==false);
assert(true || [1 2;3 4]);
assert(true || (false && unknown));
assert(false || true && true);
assert(true && false || true);
assert(true || false && false);

A=[1 2 3;4 5 6]; [r,c]=size(A); assert(r==2); assert(c==3);
[single]=sin(0); assert(single==0);
[one]=size(A)+1; assert(one==[3 4]);
[r c]=size(A); assert(r==2); assert(c==3);
f=@(x)size(x); [r,c]=f(A); assert(r==2); assert(c==3);
[r,c]=size(reshape(1:6,2,3)); assert(r==2); assert(c==3);
assert([1:3]+1==[2 3 4]);
disp('INTERPRETER ROUND TWO SCRIPT PASSED');
