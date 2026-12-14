package main

import "fmt"

func main() {
	var n int64 = 5000000
	var i int64 = 0
	var x int64 = 1
	var acc int64 = 0
	for i < n {
		x = (x*1103515245 + 12345) % 2147483647
		acc += x % 1000
		i++
	}
	fmt.Println(acc)
}
